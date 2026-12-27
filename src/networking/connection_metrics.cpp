#include "connection_metrics.hpp"

#include <algorithm>

namespace
{

using Buckets = std::array<int, connection_metrics::kBucketCount>;

int bucketFor(int valueMs)
{
	return std::clamp(valueMs, 0, connection_metrics::kOverflowBucket);
}

int percentileFromBuckets(const Buckets &buckets, int sampleCount, int percentileRank, int maxMs)
{
	if (sampleCount <= 0)
		return 0;

	// Nearest-rank percentile: smallest sample whose cumulative count covers ceil(p/100 * n).
	const qint64 rank = (static_cast<qint64>(percentileRank) * sampleCount + 99) / 100;
	qint64 cumulative = 0;
	for (size_t bucket = 0; bucket < buckets.size(); ++bucket)
	{
		cumulative += buckets[bucket];
		if (cumulative >= rank)
		{
			const bool isOverflowBucket = bucket == connection_metrics::kOverflowBucket;
			return isOverflowBucket ? std::max(maxMs, connection_metrics::kOverflowBucket)
									: static_cast<int>(bucket);
		}
	}
	return maxMs;
}

ConnectionQuality qualityFor(int sampleCount, const ConnectionStats &stats)
{
	if (sampleCount < connection_metrics::kMinQualitySamples)
		return ConnectionQuality::Measuring;
	if (stats.jitterMs <= connection_metrics::kGoodJitterMaxMs)
		return ConnectionQuality::Good;
	if (stats.jitterMs <= connection_metrics::kFairJitterMaxMs)
		return ConnectionQuality::Fair;
	return ConnectionQuality::Poor;
}

} // namespace

void ConnectionMetrics::recordRequest()
{
	++requestCount_;
	if (!requestTimer_.isValid())
	{
		requestTimer_.start();
		return;
	}
	recordInterval(static_cast<int>(requestTimer_.restart()));
}

void ConnectionMetrics::recordInterval(int intervalMs)
{
	++intervalBuckets_[bucketFor(intervalMs)];
	intervalSumMs_ += intervalMs;
	++intervalSampleCount_;
	maxIntervalMs_ = std::max(maxIntervalMs_, intervalMs);
	if (intervalMs > connection_metrics::kSlowRequestThresholdMs)
		++slowRequestCount_;
	if (intervalMs > connection_metrics::kVerySlowRequestThresholdMs)
		++verySlowRequestCount_;
}

ConnectionStats ConnectionMetrics::snapshot() const
{
	ConnectionStats stats;
	stats.requestCount = requestCount_;
	if (intervalSampleCount_ > 0)
	{
		stats.averageMs = static_cast<double>(intervalSumMs_) / intervalSampleCount_;
		stats.p50Ms = percentileFromBuckets(intervalBuckets_, intervalSampleCount_, 50, maxIntervalMs_);
		stats.p95Ms = percentileFromBuckets(intervalBuckets_, intervalSampleCount_, 95, maxIntervalMs_);
		stats.p99Ms = percentileFromBuckets(intervalBuckets_, intervalSampleCount_, 99, maxIntervalMs_);
		stats.maxMs = maxIntervalMs_;
		stats.slowRequestCount = slowRequestCount_;
		stats.verySlowRequestCount = verySlowRequestCount_;
		stats.jitterMs = std::max(0, stats.p99Ms - stats.p50Ms);
	}
	stats.quality = qualityFor(intervalSampleCount_, stats);
	return stats;
}

void ConnectionMetrics::reset()
{
	intervalBuckets_.fill(0);
	requestTimer_.invalidate();
	requestCount_ = 0;
	intervalSumMs_ = 0;
	intervalSampleCount_ = 0;
	maxIntervalMs_ = 0;
	slowRequestCount_ = 0;
	verySlowRequestCount_ = 0;
}
