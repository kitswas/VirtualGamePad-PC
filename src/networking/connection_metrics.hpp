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

struct ConnectionStats
{
	quint64 requestCount = 0;
	int windowSampleCount = 0;
	double averageMs = 0.0;
	int p50Ms = 0;
	int p95Ms = 0;
	int p99Ms = 0;
	int maxMs = 0;
	int slowRequestCount = 0;
	int verySlowRequestCount = 0;
	int jitterMs = 0;
	ConnectionQuality quality = ConnectionQuality::Measuring;
};

/**
 * @brief Collects request arrival intervals in a rolling time window.
 *
 * Request intervals measure arrival cadence and jitter; they include the client's polling
 * interval and latency variation. Statistics cover the last kRollingWindowSeconds seconds
 * with one-second granularity. Quality is based on the jitter (P99 - P50), not absolute latency.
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

	void advanceWindowTo(qint64 secondIndex);
	void addInterval(int intervalMs);
	void expireSlot(SecondSlot &slot);
	void clearSlot(SecondSlot &slot);
	void clearWindow();

	std::array<int, connection_metrics::kBucketCount> windowBuckets_{};
	std::array<SecondSlot, connection_metrics::kRollingWindowSeconds> secondSlots_{};
	QElapsedTimer requestTimer_;
	QElapsedTimer sessionTimer_;
	qint64 currentSecond_ = -1;
	quint64 requestCount_ = 0;
	qint64 windowSumMs_ = 0;
	int windowSampleCount_ = 0;
	int slowRequestCount_ = 0;
	int verySlowRequestCount_ = 0;
};
