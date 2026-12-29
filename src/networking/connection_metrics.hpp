#pragma once

#include <QElapsedTimer>
#include <QtGlobal>
#include <array>

namespace connection_metrics
{
inline constexpr int kRollingWindowSeconds = 60;
inline constexpr int kGoodJitterMaxMs = 50;
inline constexpr int kFairJitterMaxMs = 150;
inline constexpr int kMinQualitySamples = 20;
inline constexpr int kSlowRequestThresholdMs = 100;
inline constexpr int kVerySlowRequestThresholdMs = 200;
inline constexpr int kOverflowBucket = 1000;
inline constexpr int kBucketCount = kOverflowBucket + 1;
} // namespace connection_metrics

enum class ConnectionQuality
{
	Measuring,
	Good,
	Fair,
	Poor
};

struct IntervalStats
{
	int sampleCount = 0;
	double averageMs = 0.0;
	int p50Ms = 0;
	int p95Ms = 0;
	int p99Ms = 0;
	int maxMs = 0;
	int slowRequestCount = 0;
	int verySlowRequestCount = 0;
	int jitterMs = 0;
};

struct ConnectionStats
{
	quint64 requestCount = 0;
	IntervalStats session;
	IntervalStats recent;
	ConnectionQuality quality = ConnectionQuality::Measuring;
};

/**
 * @brief Collects request arrival intervals for the session and the last 60 seconds.
 *
 * Session stats cover the whole connection. Recent stats cover the last
 * kRollingWindowSeconds seconds with one-second granularity and drive the live quality
 * badge and tail alert. Quality is based on jitter (P99 - P50), not absolute latency.
 */
class ConnectionMetrics
{
  public:
	void recordRequest();
	ConnectionStats snapshot() const;
	void reset();

  private:
	struct SecondSlot
	{
		qint64 second = -1;
		std::array<int, connection_metrics::kBucketCount> buckets{};
		qint64 sumMs = 0;
		int sampleCount = 0;
		int slowCount = 0;
		int verySlowCount = 0;
		int maxMs = 0;
	};

	void recordSessionInterval(int intervalMs);
	void recordRecentInterval(int intervalMs);
	void advanceWindowTo(qint64 secondIndex);
	void expireSlot(SecondSlot &slot);
	void clearSlot(SecondSlot &slot);
	void clearRecentWindow();

	std::array<int, connection_metrics::kBucketCount> sessionBuckets_{};
	std::array<int, connection_metrics::kBucketCount> recentBuckets_{};
	std::array<SecondSlot, connection_metrics::kRollingWindowSeconds> secondSlots_{};
	QElapsedTimer requestTimer_;
	QElapsedTimer sessionTimer_;
	qint64 currentSecond_ = -1;
	quint64 requestCount_ = 0;
	qint64 sessionSumMs_ = 0;
	int sessionSampleCount_ = 0;
	int sessionMaxMs_ = 0;
	int sessionSlowRequestCount_ = 0;
	int sessionVerySlowRequestCount_ = 0;
	qint64 recentSumMs_ = 0;
	int recentSampleCount_ = 0;
	int recentSlowRequestCount_ = 0;
	int recentVerySlowRequestCount_ = 0;
};
