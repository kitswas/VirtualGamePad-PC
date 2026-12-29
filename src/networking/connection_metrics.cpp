#include "connection_metrics.hpp"

#include <algorithm>
#include <limits>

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
			return static_cast<int>(bucket);
	}
	return maxMs;
}

IntervalStats statsFromBuckets(const Buckets &buckets,
							   int sampleCount,
							   qint64 sumMs,
							   int maxMs,
							   int slowRequestCount,
							   int verySlowRequestCount)
{
	IntervalStats stats;
	stats.sampleCount = sampleCount;
	stats.slowRequestCount = slowRequestCount;
	stats.verySlowRequestCount = verySlowRequestCount;
	if (sampleCount <= 0)
		return stats;

	stats.averageMs = static_cast<double>(sumMs) / sampleCount;
	stats.p50Ms = percentileFromBuckets(buckets, sampleCount, 50, maxMs);
	stats.p95Ms = percentileFromBuckets(buckets, sampleCount, 95, maxMs);
	stats.p99Ms = percentileFromBuckets(buckets, sampleCount, 99, maxMs);
	stats.maxMs = maxMs;
	stats.jitterMs = std::max(0, stats.p99Ms - stats.p50Ms);
	return stats;
}

ConnectionQuality qualityFor(int sampleCount, int jitterMs)
{
	using enum ConnectionQuality;
	if (sampleCount < connection_metrics::kMinQualitySamples)
		return Measuring;
	if (jitterMs <= connection_metrics::kGoodJitterMaxMs)
		return Good;
	if (jitterMs <= connection_metrics::kFairJitterMaxMs)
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

	const qint64 elapsedMs = requestTimer_.restart();
	const int intervalMs = static_cast<int>(std::min<qint64>(elapsedMs, std::numeric_limits<int>::max()));
	recordSessionInterval(intervalMs);
	advanceWindowTo(sessionTimer_.elapsed() / 1000);
	recordRecentInterval(intervalMs);
}

void ConnectionMetrics::recordSessionInterval(int intervalMs)
{
	++sessionBuckets_[static_cast<size_t>(bucketFor(intervalMs))];
	sessionSumMs_ += intervalMs;
	++sessionSampleCount_;
	sessionMaxMs_ = std::max(sessionMaxMs_, intervalMs);
	if (intervalMs > connection_metrics::kSlowRequestThresholdMs)
		++sessionSlowRequestCount_;
	if (intervalMs > connection_metrics::kVerySlowRequestThresholdMs)
		++sessionVerySlowRequestCount_;
}

void ConnectionMetrics::recordRecentInterval(int intervalMs)
{
	SecondSlot &slot =
		secondSlots_[static_cast<size_t>(currentSecond_ % connection_metrics::kRollingWindowSeconds)];
	const int bucket = bucketFor(intervalMs);

	++slot.buckets[static_cast<size_t>(bucket)];
	++recentBuckets_[static_cast<size_t>(bucket)];
	slot.sumMs += intervalMs;
	recentSumMs_ += intervalMs;
	++slot.sampleCount;
	++recentSampleCount_;
	slot.maxMs = std::max(slot.maxMs, intervalMs);
	if (intervalMs > connection_metrics::kSlowRequestThresholdMs)
	{
		++slot.slowCount;
		++recentSlowRequestCount_;
	}
	if (intervalMs > connection_metrics::kVerySlowRequestThresholdMs)
	{
		++slot.verySlowCount;
		++recentVerySlowRequestCount_;
	}
}

void ConnectionMetrics::advanceWindowTo(qint64 secondIndex)
{
	if (secondIndex == currentSecond_)
		return;

	if (currentSecond_ < 0 || secondIndex - currentSecond_ >= connection_metrics::kRollingWindowSeconds)
	{
		clearRecentWindow();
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

void ConnectionMetrics::expireSlot(SecondSlot &slot)
{
	for (size_t bucket = 0; bucket < slot.buckets.size(); ++bucket)
		recentBuckets_[bucket] -= slot.buckets[bucket];
	recentSumMs_ -= slot.sumMs;
	recentSampleCount_ -= slot.sampleCount;
	recentSlowRequestCount_ -= slot.slowCount;
	recentVerySlowRequestCount_ -= slot.verySlowCount;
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

void ConnectionMetrics::clearRecentWindow()
{
	for (SecondSlot &slot : secondSlots_)
		clearSlot(slot);
	recentBuckets_.fill(0);
	recentSumMs_ = 0;
	recentSampleCount_ = 0;
	recentSlowRequestCount_ = 0;
	recentVerySlowRequestCount_ = 0;
}

ConnectionStats ConnectionMetrics::snapshot()
{
	if (sessionTimer_.isValid())
		advanceWindowTo(sessionTimer_.elapsed() / 1000);

	ConnectionStats stats;
	stats.requestCount = requestCount_;

	stats.session = statsFromBuckets(sessionBuckets_,
									 sessionSampleCount_,
									 sessionSumMs_,
									 sessionMaxMs_,
									 sessionSlowRequestCount_,
									 sessionVerySlowRequestCount_);

	int recentMaxMs = 0;
	for (const SecondSlot &slot : secondSlots_)
		recentMaxMs = std::max(recentMaxMs, slot.maxMs);
	stats.recent = statsFromBuckets(recentBuckets_,
									recentSampleCount_,
									recentSumMs_,
									recentMaxMs,
									recentSlowRequestCount_,
									recentVerySlowRequestCount_);

	stats.quality = qualityFor(recentSampleCount_, stats.recent.jitterMs);
	return stats;
}

void ConnectionMetrics::reset()
{
	sessionBuckets_.fill(0);
	sessionSumMs_ = 0;
	sessionSampleCount_ = 0;
	sessionMaxMs_ = 0;
	sessionSlowRequestCount_ = 0;
	sessionVerySlowRequestCount_ = 0;
	clearRecentWindow();
	requestTimer_.invalidate();
	sessionTimer_.invalidate();
	currentSecond_ = -1;
	requestCount_ = 0;
}
