#pragma once

#include "../networking/connection_metrics.hpp"

#include <QFrame>
#include <QList>
#include <QString>
#include <memory>

class QLabel;

namespace Ui
{
class ConnectionStatusPanel;
}

enum class ConnectionView
{
	Disconnected,
	Connected,
	LastSession
};

struct ConnectionViewState
{
	ConnectionView view = ConnectionView::Disconnected;
	QString deviceText;
	ConnectionStats stats;
};

/**
 * @brief Shows connected device, request interval quality, and tail diagnostics.
 *
 * UI policy (quality wording, colors, metric formatting, visibility) stays inside this module.
 */
class ConnectionStatusPanel : public QFrame
{
	Q_OBJECT

  public:
	explicit ConnectionStatusPanel(QWidget *parent = nullptr);
	~ConnectionStatusPanel() override;

	void setState(const ConnectionViewState &state);

  private:
	void applyQuality(ConnectionQuality quality);
	void applyMetrics(const ConnectionStats &stats, ConnectionView view);
	void applyTailAlert(const IntervalStats &recent);

	std::unique_ptr<Ui::ConnectionStatusPanel> ui;
	QList<QLabel *> metricValueLabels_;
};
