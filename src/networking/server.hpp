#pragma once

#include "connection_metrics.hpp"
#include "executor.hpp"
#include "ui/connectionstatuspanel.hpp"

#include <QByteArray>
#include <QDialog>
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>

class QTimer;

namespace Ui
{
class Server;
}

class Server : public QWidget
{
	Q_OBJECT

  signals:
	void navigateBack();

  public:
	explicit Server(QWidget *parent = nullptr);
	~Server() override;
	QTcpServer *tcpServer = nullptr;

  private slots:
	void handleConnection();
	void destroyServer();

  private:
	void initServer();
	void serveClient();
	void refreshConnectionView();
	QString connectionSessionStatsText(const ConnectionStats &stats) const;
	QString connectionRecentStatsText(const ConnectionStats &stats) const;
	void logConnectionSessionStats(const ConnectionStats &stats);
	void showConnectionView(ConnectionView view, const QString &deviceText);

	Ui::Server *ui;
	QTcpSocket *clientConnection;
	bool isGamepadConnected;
	ConnectionMetrics connectionMetrics_;
	QTimer *statsTimer_ = nullptr;
	int statsLogTicks_ = 0;
	QString connectedDeviceText_;
	QByteArray dataBuffer; // Buffer to store incoming data
	std::unique_ptr<ExecutorInterface> executor = nullptr;
};
