#pragma once

#include <QElapsedTimer>
#include <QtGlobal>
#include <array>

namespace connection_metrics
{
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
 * @brief Collects request arrival intervals for one connection.
 *
 * Request intervals measure arrival cadence and jitter; they include the client's polling
 * interval and latency variation. Quality is based on the request interval tail excess
 * (P99 - P50), not on absolute latency.
 */
class ConnectionMetrics
{
  public:
	void recordRequest();
	ConnectionStats snapshot() const;
	void reset();

  private:
	void recordInterval(int intervalMs);

	std::array<int, connection_metrics::kBucketCount> intervalBuckets_{};
	QElapsedTimer requestTimer_;
	quint64 requestCount_ = 0;
	qint64 intervalSumMs_ = 0;
	int intervalSampleCount_ = 0;
	int maxIntervalMs_ = 0;
	int slowRequestCount_ = 0;
	int verySlowRequestCount_ = 0;
};
