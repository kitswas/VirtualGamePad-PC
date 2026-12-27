#include "connectionstatuspanel.hpp"

#include "ui_connectionstatuspanel.h"

#include <QLabel>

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
	switch (quality)
	{
	case ConnectionQuality::Good:
		return {QStringLiteral("Good"), QStringLiteral("#1b5e20"), QStringLiteral("#e6f4ea")};
	case ConnectionQuality::Fair:
		return {QStringLiteral("Fair"), QStringLiteral("#8a5300"), QStringLiteral("#fff1db")};
	case ConnectionQuality::Poor:
		return {QStringLiteral("Poor"), QStringLiteral("#b71c1c"), QStringLiteral("#fdecea")};
	case ConnectionQuality::Measuring:
		break;
	}
	return {QStringLiteral("Measuring\u2026"), QStringLiteral("#555555"), QStringLiteral("#e8e8e8")};
}

QString qualityTooltip(bool rttUnavailable)
{
	if (rttUnavailable)
		return QObject::tr(
			"Network RTT is unavailable for this connection; request interval diagnostics only.");
	return QObject::
		tr("Network RTT quality from latest sample: Good \u2264 %1 ms \u00B7 Fair \u2264 %2 ms \u00B7 Poor > %2 ms.")
			.arg(connection_metrics::kGoodRttMaxMs)
			.arg(connection_metrics::kFairRttMaxMs);
}

QString formatRttMs(int milliseconds)
{
	if (milliseconds <= 0)
		return QObject::tr("<1 ms");
	return QObject::tr("%1 ms").arg(milliseconds);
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

QString tailAlertStyle(const RequestIntervalStats &intervals)
{
	if (intervals.verySlowRequestCount > 0)
		return QStringLiteral("QLabel { color: #b71c1c; background-color: #fdecea; border: 1px solid "
							  "#f5c6cb; border-radius: 4px; padding: 6px 8px; }");
	if (intervals.slowRequestCount > 0)
		return QStringLiteral("QLabel { color: #8a5300; background-color: #fff1db; border: 1px solid "
							  "#f0d199; border-radius: 4px; padding: 6px 8px; }");
	return neutralTailStyle();
}

} // namespace

ConnectionStatusPanel::ConnectionStatusPanel(QWidget *parent)
	: QFrame(parent), ui(new Ui::ConnectionStatusPanel)
{
	ui->setupUi(this);
	rttValueLabels_ = {ui->rttP50Value, ui->rttP95Value, ui->rttP99Value, ui->rttMaxValue};

	for (QLabel *valueLabel : rttValueLabels_)
		valueLabel->setObjectName(QStringLiteral("metricValue"));
	for (QLabel *captionLabel :
		 QList<QLabel *>{ui->rttP50Caption, ui->rttP95Caption, ui->rttP99Caption, ui->rttMaxCaption})
		captionLabel->setObjectName(QStringLiteral("metricCaption"));

	setStyleSheet(QStringLiteral(
		"QFrame#ConnectionStatusPanel { border: 1px solid #c8c8c8; border-radius: 8px; background-color: #fafafa; }"
		"QLabel#rttTitleLabel { color: #555555; font-size: 11px; font-weight: 600; }"
		"QLabel#metricValue { font-size: 16px; font-weight: 600; }"
		"QLabel#metricCaption { color: #666666; font-size: 11px; }"
		"QLabel#contextLabel { color: #666666; font-size: 11px; }"
		"QLabel#hintLabel { color: #666666; }"
		"QLabel#intervalLabel { color: #555555; }"));

	setState(ConnectionViewState{});
}

ConnectionStatusPanel::~ConnectionStatusPanel()
{
	delete ui;
}

void ConnectionStatusPanel::setState(const ConnectionViewState &state)
{
	const bool hasDevice = state.view != ConnectionView::Disconnected;
	ui->hintLabel->setVisible(!hasDevice);
	ui->qualityBadge->setVisible(hasDevice);
	ui->contextLabel->setVisible(state.view == ConnectionView::LastSession);
	ui->statsHost->setVisible(hasDevice);

	if (!hasDevice)
	{
		ui->deviceLabel->setText(tr("No device connected"));
		return;
	}

	ui->deviceLabel->setText(state.deviceText.isEmpty() ? tr("No device connected") : state.deviceText);
	applyQuality(state.stats.quality, state.stats.rtt.unavailable);
	applyMetrics(state.stats);
}

void ConnectionStatusPanel::applyQuality(ConnectionQuality quality, bool rttUnavailable)
{
	const QualityStyle style = qualityStyle(quality);
	const QString text =
		rttUnavailable && quality == ConnectionQuality::Measuring ? tr("RTT unavailable") : style.name;
	ui->qualityBadge->setText(text);
	ui->qualityBadge->setStyleSheet(
		QStringLiteral("QLabel { color: %1; background-color: %2; border-radius: "
					   "9px; padding: 2px 9px; font-weight: 600; }")
			.arg(style.foreground, style.background));
	ui->qualityBadge->setToolTip(qualityTooltip(rttUnavailable));
	ui->qualityBadge->setAccessibleName(tr("Connection quality: %1").arg(text));
}

void ConnectionStatusPanel::applyMetrics(const ConnectionStats &stats)
{
	if (stats.rtt.sampleCount > 0)
	{
		const int values[] = {stats.rtt.p50Ms, stats.rtt.p95Ms, stats.rtt.p99Ms, stats.rtt.maxMs};
		for (int i = 0; i < rttValueLabels_.size(); ++i)
			rttValueLabels_.at(i)->setText(formatRttMs(values[i]));
	}
	else
	{
		for (QLabel *valueLabel : rttValueLabels_)
			valueLabel->setText(QStringLiteral("\u2014"));
	}

	const RequestIntervalStats &intervals = stats.intervals;
	if (intervals.requestCount < 2)
	{
		ui->intervalLabel->setText(tr("Request interval: waiting for samples\u2026"));
		ui->tailLabel->setText(tr("Collecting request interval samples\u2026"));
		ui->tailLabel->setStyleSheet(neutralTailStyle());
		return;
	}

	ui->intervalLabel->setText(tr("Request interval: P50 %1 \u00B7 P95 %2 \u00B7 P99 %3 \u00B7 Max %4")
								   .arg(formatIntervalMs(intervals.p50Ms),
										formatIntervalMs(intervals.p95Ms),
										formatIntervalMs(intervals.p99Ms),
										formatIntervalMs(intervals.maxMs)));
	applyTailAlert(intervals);
}

void ConnectionStatusPanel::applyTailAlert(const RequestIntervalStats &intervals)
{
	if (intervals.slowRequestCount == 0 && intervals.verySlowRequestCount == 0)
	{
		ui->tailLabel->setText(
			tr("No slow requests over %1 ms").arg(connection_metrics::kSlowRequestThresholdMs));
	}
	else if (intervals.verySlowRequestCount == 0)
	{
		ui->tailLabel->setText(tr("Tail: %1 requests > %2 ms")
								   .arg(intervals.slowRequestCount)
								   .arg(connection_metrics::kSlowRequestThresholdMs));
	}
	else
	{
		ui->tailLabel->setText(tr("Tail: %1 requests > %2 ms \u00B7 %3 > %4 ms")
								   .arg(intervals.slowRequestCount)
								   .arg(connection_metrics::kSlowRequestThresholdMs)
								   .arg(intervals.verySlowRequestCount)
								   .arg(connection_metrics::kVerySlowRequestThresholdMs));
	}
	ui->tailLabel->setStyleSheet(tailAlertStyle(intervals));
	ui->tailLabel->setAccessibleName(ui->tailLabel->text());
}
