#pragma once

#include <QElapsedTimer>
#include <QtGlobal>
#include <array>
#include <optional>

namespace connection_metrics
{
inline constexpr int kGoodRttMaxMs = 30;
inline constexpr int kFairRttMaxMs = 100;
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

struct RequestIntervalStats
{
	quint64 requestCount = 0;
	double averageMs = 0.0;
	int p50Ms = 0;
	int p95Ms = 0;
	int p99Ms = 0;
	int maxMs = 0;
	int slowRequestCount = 0;
	int verySlowRequestCount = 0;
};

struct RttStats
{
	int sampleCount = 0;
	int p50Ms = 0;
	int p95Ms = 0;
	int p99Ms = 0;
	int maxMs = 0;
	bool unavailable = false;
};

struct ConnectionStats
{
	RequestIntervalStats intervals;
	RttStats rtt;
	ConnectionQuality quality = ConnectionQuality::Measuring;
};

/**
 * @brief Collects request arrival intervals and network RTT samples for one connection.
 *
 * Request intervals measure arrival cadence and jitter; they include the client's polling
 * interval and latency variation. Network RTT samples measure transport latency from the OS.
 */
class ConnectionMetrics
{
  public:
	void recordRequest();
	void recordRttSample(std::optional<int> rttMs);
	ConnectionStats snapshot() const;
	void reset();

  private:
	void recordInterval(int intervalMs);
	ConnectionQuality quality() const;

	std::array<int, connection_metrics::kBucketCount> intervalBuckets_{};
	std::array<int, connection_metrics::kBucketCount> rttBuckets_{};
	QElapsedTimer requestTimer_;
	quint64 requestCount_ = 0;
	qint64 intervalSumMs_ = 0;
	int intervalSampleCount_ = 0;
	int maxIntervalMs_ = 0;
	int slowRequestCount_ = 0;
	int verySlowRequestCount_ = 0;
	int rttSampleCount_ = 0;
	int rttFailedSamples_ = 0;
	int maxRttMs_ = 0;
	std::optional<int> latestRttMs_;
};
