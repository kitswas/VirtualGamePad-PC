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
	using enum ConnectionQuality;
	if (sampleCount < connection_metrics::kMinQualitySamples)
		return Measuring;
	if (stats.jitterMs <= connection_metrics::kGoodJitterMaxMs)
		return Good;
	if (stats.jitterMs <= connection_metrics::kFairJitterMaxMs)
		return Fair;
	return Poor;
}

} // namespace

void ConnectionMetrics::recordRequest()
{
	++requestCount_;
	if (!requestTimer_.isValid())
	{
		requestTimer_.start();
		sessionTimer_.start();
		return;
	}

	const int intervalMs = static_cast<int>(requestTimer_.restart());
	advanceWindowTo(sessionTimer_.elapsed() / 1000);
	addInterval(intervalMs);
}

void ConnectionMetrics::advanceWindowTo(qint64 secondIndex)
{
	if (secondIndex == currentSecond_)
		return;

	if (currentSecond_ < 0 || secondIndex - currentSecond_ >= connection_metrics::kRollingWindowSeconds)
	{
		clearWindow();
		currentSecond_ = secondIndex;
		secondSlots_[static_cast<size_t>(secondIndex % connection_metrics::kRollingWindowSeconds)].second =
			secondIndex;
		return;
	}

	for (qint64 second = currentSecond_ + 1; second <= secondIndex; ++second)
	{
		SecondSlot &slot =
			secondSlots_[static_cast<size_t>(second % connection_metrics::kRollingWindowSeconds)];
		expireSlot(slot);
		slot.second = second;
	}
	currentSecond_ = secondIndex;
}

void ConnectionMetrics::addInterval(int intervalMs)
{
	SecondSlot &slot =
		secondSlots_[static_cast<size_t>(currentSecond_ % connection_metrics::kRollingWindowSeconds)];
	const int bucket = bucketFor(intervalMs);

	++slot.buckets[static_cast<size_t>(bucket)];
	++windowBuckets_[static_cast<size_t>(bucket)];
	slot.sumMs += intervalMs;
	windowSumMs_ += intervalMs;
	++slot.sampleCount;
	++windowSampleCount_;
	slot.maxMs = std::max(slot.maxMs, intervalMs);
	if (intervalMs > connection_metrics::kSlowRequestThresholdMs)
	{
		++slot.slowCount;
		++slowRequestCount_;
	}
	if (intervalMs > connection_metrics::kVerySlowRequestThresholdMs)
	{
		++slot.verySlowCount;
		++verySlowRequestCount_;
	}
}

void ConnectionMetrics::expireSlot(SecondSlot &slot)
{
	for (size_t bucket = 0; bucket < slot.buckets.size(); ++bucket)
		windowBuckets_[bucket] -= slot.buckets[bucket];
	windowSumMs_ -= slot.sumMs;
	windowSampleCount_ -= slot.sampleCount;
	slowRequestCount_ -= slot.slowCount;
	verySlowRequestCount_ -= slot.verySlowCount;
	clearSlot(slot);
}

void ConnectionMetrics::clearSlot(SecondSlot &slot)
{
	slot.second = -1;
	slot.buckets.fill(0);
	slot.sumMs = 0;
	slot.sampleCount = 0;
	slot.slowCount = 0;
	slot.verySlowCount = 0;
	slot.maxMs = 0;
}

void ConnectionMetrics::clearWindow()
{
	for (SecondSlot &slot : secondSlots_)
		clearSlot(slot);
	windowBuckets_.fill(0);
	windowSumMs_ = 0;
	windowSampleCount_ = 0;
	slowRequestCount_ = 0;
	verySlowRequestCount_ = 0;
}

ConnectionStats ConnectionMetrics::snapshot() const
{
	ConnectionStats stats;
	stats.requestCount = requestCount_;
	stats.windowSampleCount = windowSampleCount_;
	if (windowSampleCount_ > 0)
	{
		int maxIntervalMs = 0;
		for (const SecondSlot &slot : secondSlots_)
			maxIntervalMs = std::max(maxIntervalMs, slot.maxMs);

		stats.averageMs = static_cast<double>(windowSumMs_) / windowSampleCount_;
		stats.p50Ms = percentileFromBuckets(windowBuckets_, windowSampleCount_, 50, maxIntervalMs);
		stats.p95Ms = percentileFromBuckets(windowBuckets_, windowSampleCount_, 95, maxIntervalMs);
		stats.p99Ms = percentileFromBuckets(windowBuckets_, windowSampleCount_, 99, maxIntervalMs);
		stats.maxMs = maxIntervalMs;
		stats.slowRequestCount = slowRequestCount_;
		stats.verySlowRequestCount = verySlowRequestCount_;
		stats.jitterMs = std::max(0, stats.p99Ms - stats.p50Ms);
	}
	stats.quality = qualityFor(windowSampleCount_, stats);
	return stats;
}

void ConnectionMetrics::reset()
{
	clearWindow();
	requestTimer_.invalidate();
	sessionTimer_.invalidate();
	currentSecond_ = -1;
	requestCount_ = 0;
}
