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

} // namespace

ConnectionQuality ConnectionMetrics::quality() const
{
	if (!latestRttMs_)
		return ConnectionQuality::Measuring;
	if (*latestRttMs_ <= connection_metrics::kGoodRttMaxMs)
		return ConnectionQuality::Good;
	if (*latestRttMs_ <= connection_metrics::kFairRttMaxMs)
		return ConnectionQuality::Fair;
	return ConnectionQuality::Poor;
}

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

void ConnectionMetrics::recordRttSample(std::optional<int> rttMs)
{
	if (!rttMs || *rttMs < 0)
	{
		++rttFailedSamples_;
		return;
	}

	++rttSampleCount_;
	++rttBuckets_[bucketFor(*rttMs)];
	maxRttMs_ = std::max(maxRttMs_, *rttMs);
	latestRttMs_ = *rttMs;
}

ConnectionStats ConnectionMetrics::snapshot() const
{
	ConnectionStats stats;

	RequestIntervalStats &intervals = stats.intervals;
	intervals.requestCount = requestCount_;
	if (intervalSampleCount_ > 0)
	{
		intervals.averageMs = static_cast<double>(intervalSumMs_) / intervalSampleCount_;
		intervals.p50Ms = percentileFromBuckets(intervalBuckets_, intervalSampleCount_, 50, maxIntervalMs_);
		intervals.p95Ms = percentileFromBuckets(intervalBuckets_, intervalSampleCount_, 95, maxIntervalMs_);
		intervals.p99Ms = percentileFromBuckets(intervalBuckets_, intervalSampleCount_, 99, maxIntervalMs_);
		intervals.maxMs = maxIntervalMs_;
		intervals.slowRequestCount = slowRequestCount_;
		intervals.verySlowRequestCount = verySlowRequestCount_;
	}

	RttStats &rtt = stats.rtt;
	rtt.sampleCount = rttSampleCount_;
	rtt.unavailable = rttSampleCount_ == 0 && rttFailedSamples_ > 0;
	if (rttSampleCount_ > 0)
	{
		rtt.p50Ms = percentileFromBuckets(rttBuckets_, rttSampleCount_, 50, maxRttMs_);
		rtt.p95Ms = percentileFromBuckets(rttBuckets_, rttSampleCount_, 95, maxRttMs_);
		rtt.p99Ms = percentileFromBuckets(rttBuckets_, rttSampleCount_, 99, maxRttMs_);
		rtt.maxMs = maxRttMs_;
	}

	stats.quality = quality();
	return stats;
}

void ConnectionMetrics::reset()
{
	intervalBuckets_.fill(0);
	rttBuckets_.fill(0);
	requestTimer_.invalidate();
	requestCount_ = 0;
	intervalSumMs_ = 0;
	intervalSampleCount_ = 0;
	maxIntervalMs_ = 0;
	slowRequestCount_ = 0;
	verySlowRequestCount_ = 0;
	rttSampleCount_ = 0;
	rttFailedSamples_ = 0;
	maxRttMs_ = 0;
	latestRttMs_.reset();
}
