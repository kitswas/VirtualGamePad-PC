#include "connectionstatuspanel.hpp"

#include "ui_connectionstatuspanel.h"

#include <QLabel>
#include <array>

namespace
{

struct QualityStyle
{
	QString name;
	QString foreground;
	QString background;
};

QualityStyle qualityStyle(ConnectionQuality quality)
{
	using enum ConnectionQuality;
	switch (quality)
	{
	case Good:
		return {QStringLiteral("Good"), QStringLiteral("#1b5e20"), QStringLiteral("#e6f4ea")};
	case Fair:
		return {QStringLiteral("Fair"), QStringLiteral("#8a5300"), QStringLiteral("#fff1db")};
	case Poor:
		return {QStringLiteral("Poor"), QStringLiteral("#b71c1c"), QStringLiteral("#fdecea")};
	case Measuring:
		break;
	}
	return {QStringLiteral("Measuring\u2026"), QStringLiteral("#555555"), QStringLiteral("#e8e8e8")};
}

QString qualityTooltip()
{
	return QObject::tr("Input quality from jitter over the last %1 s (P99 - P50): Good \u2264 %2 ms "
					   "\u00B7 Fair \u2264 %3 ms \u00B7 Poor > %3 ms. Needs %4 samples.")
		.arg(connection_metrics::kRollingWindowSeconds)
		.arg(connection_metrics::kGoodJitterMaxMs)
		.arg(connection_metrics::kFairJitterMaxMs)
		.arg(connection_metrics::kMinQualitySamples);
}

QString formatIntervalMs(int milliseconds)
{
	return QObject::tr("%1 ms").arg(milliseconds);
}

QString neutralTailStyle()
{
	return QStringLiteral("QLabel { color: #555555; background-color: #f2f2f2; border: 1px solid "
						  "#d6d6d6; border-radius: 4px; padding: 6px 8px; }");
}

QString tailAlertStyle(const ConnectionStats &stats)
{
	if (stats.verySlowRequestCount > 0)
		return QStringLiteral("QLabel { color: #b71c1c; background-color: #fdecea; border: 1px solid "
							  "#f5c6cb; border-radius: 4px; padding: 6px 8px; }");
	if (stats.slowRequestCount > 0)
		return QStringLiteral("QLabel { color: #8a5300; background-color: #fff1db; border: 1px solid "
							  "#f0d199; border-radius: 4px; padding: 6px 8px; }");
	return neutralTailStyle();
}

} // namespace

ConnectionStatusPanel::ConnectionStatusPanel(QWidget *parent)
	: QFrame(parent), ui(std::make_unique<Ui::ConnectionStatusPanel>())
{
	ui->setupUi(this);
	metricValueLabels_ = {ui->p50Value, ui->p95Value, ui->p99Value, ui->maxValue};
	ui->jitterHint->setHelpText(tr("Jitter is request interval variation (P99 - P50) over the last %1 s.")
									.arg(connection_metrics::kRollingWindowSeconds));

	for (QLabel *valueLabel : metricValueLabels_)
		valueLabel->setObjectName(QStringLiteral("metricValue"));
	for (QLabel *captionLabel :
		 QList<QLabel *>{ui->p50Caption, ui->p95Caption, ui->p99Caption, ui->maxCaption})
		captionLabel->setObjectName(QStringLiteral("metricCaption"));

	setStyleSheet(QStringLiteral(
		"QFrame#ConnectionStatusPanel { border: 1px solid #c8c8c8; border-radius: 8px; background-color: #fafafa; }"
		"QLabel#metricValue { font-size: 16px; font-weight: 600; }"
		"QLabel#metricCaption { color: #666666; font-size: 11px; }"
		"QLabel#formulaLabel { color: #555555; font-size: 11px; font-weight: 600; }"
		"QLabel#contextLabel { color: #666666; font-size: 11px; }"
		"QLabel#hintLabel { color: #666666; }"
		"QLabel#jitterLabel { color: #555555; }"));

	setState(ConnectionViewState{});
}

ConnectionStatusPanel::~ConnectionStatusPanel() = default;

void ConnectionStatusPanel::setState(const ConnectionViewState &state)
{
	const bool hasDevice = state.view != ConnectionView::Disconnected;
	const bool isConnected = state.view == ConnectionView::Connected;
	ui->hintLabel->setVisible(!hasDevice);
	ui->qualityBadge->setVisible(isConnected);
	ui->qualityHint->setVisible(isConnected);
	ui->contextLabel->setVisible(state.view == ConnectionView::LastSession);
	ui->statsHost->setVisible(hasDevice);

	if (!hasDevice)
	{
		ui->deviceLabel->setText(tr("No device connected"));
		return;
	}

	ui->deviceLabel->setText(state.deviceText.isEmpty() ? tr("No device connected") : state.deviceText);
	if (isConnected)
		applyQuality(state.stats.quality);
	applyMetrics(state.stats);
}

void ConnectionStatusPanel::applyQuality(ConnectionQuality quality)
{
	const QualityStyle style = qualityStyle(quality);
	ui->qualityBadge->setText(style.name);
	ui->qualityBadge->setStyleSheet(
		QStringLiteral("QLabel { color: %1; background-color: %2; border-radius: "
					   "9px; padding: 2px 9px; font-weight: 600; }")
			.arg(style.foreground, style.background));
	ui->qualityHint->setHelpText(qualityTooltip());
	ui->qualityBadge->setAccessibleName(tr("Connection quality: %1").arg(style.name));
}

void ConnectionStatusPanel::applyMetrics(const ConnectionStats &stats)
{
	if (stats.windowSampleCount < 1)
	{
		for (QLabel *valueLabel : metricValueLabels_)
			valueLabel->setText(QStringLiteral("\u2014"));
		ui->jitterLabel->setText(tr("Collecting request interval samples\u2026"));
		ui->tailLabel->setText(tr("Waiting for input samples\u2026"));
		ui->tailLabel->setStyleSheet(neutralTailStyle());
		return;
	}

	const std::array values = {stats.p50Ms, stats.p95Ms, stats.p99Ms, stats.maxMs};
	for (std::size_t i = 0; i < values.size(); ++i)
		metricValueLabels_.at(static_cast<qsizetype>(i))->setText(formatIntervalMs(values[i]));

	ui->jitterLabel->setText(tr("Jitter: %1 \u00B7 Requests (%2 s): %3")
								 .arg(formatIntervalMs(stats.jitterMs))
								 .arg(connection_metrics::kRollingWindowSeconds)
								 .arg(stats.windowSampleCount));
	applyTailAlert(stats);
}

void ConnectionStatusPanel::applyTailAlert(const ConnectionStats &stats)
{
	if (stats.slowRequestCount == 0 && stats.verySlowRequestCount == 0)
	{
		ui->tailLabel->setText(
			tr("No slow requests over %1 ms").arg(connection_metrics::kSlowRequestThresholdMs));
	}
	else if (stats.verySlowRequestCount == 0)
	{
		ui->tailLabel->setText(tr("Tail: %1 requests > %2 ms")
								   .arg(stats.slowRequestCount)
								   .arg(connection_metrics::kSlowRequestThresholdMs));
	}
	else
	{
		ui->tailLabel->setText(tr("Tail: %1 requests > %2 ms \u00B7 %3 > %4 ms")
								   .arg(stats.slowRequestCount)
								   .arg(connection_metrics::kSlowRequestThresholdMs)
								   .arg(stats.verySlowRequestCount)
								   .arg(connection_metrics::kVerySlowRequestThresholdMs));
	}
	ui->tailLabel->setStyleSheet(tailAlertStyle(stats));
	ui->tailLabel->setAccessibleName(ui->tailLabel->text());
}
