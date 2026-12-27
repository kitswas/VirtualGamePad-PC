#include "server.hpp"

#include "../settings/settings_singleton.hpp"
#include "qrcodegen.hpp"
#include "ui_server.h"

#include <QByteArray>
#include <QDataStream>
#include <QHostAddress>
#include <QList>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QThread>
#include <algorithm>
#include <numeric>

static int percentile(const QList<int> &sortedValues, int percentileRank)
{
	if (sortedValues.isEmpty())
		return 0;
	const qsizetype rank =
		qBound<qsizetype>(1, (percentileRank * sortedValues.size() + 99) / 100, sortedValues.size());
	return sortedValues.at(rank - 1);
}

/**
 * @brief Creates a QR code from a string
 *
 * This function uses [Nayuki's QR Code Generator
 * library](https://github.com/nayuki/QR-Code-generator/tree/master/cpp).\n Guided by:
 * https://stackoverflow.com/a/39951669/8659747
 * @param data The string to encode
 * @param border The padding around the QR code (in pixels)
 * @param scalingFactor The scaling factor for the final image
 * @return QImage
 */
QImage createQR(const QString &data, const int border = 1, const uint scalingFactor = 10)
{
	QByteArray dataUtf8 = data.toUtf8();
	const char *str = dataUtf8.constData();
	qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(str, qrcodegen::QrCode::Ecc::HIGH);
	const int s = qr.getSize(); // s is the length of a side of the QR code
	qDebug() << "QR code generated with size: " << s;
	QImage image(s + 2 * border, s + 2 * border, QImage::Format_Mono);
	image.setColor(1, QColor("black").rgb());
	image.setColor(0, QColor("white").rgb());
	image.fill(0); // Whitewash
	for (int y = 0; y < s; y++)
	{
		for (int x = 0; x < s; x++)
		{
			const int color = qr.getModule(x, y); // 0 for white, 1 for black
			image.setPixel(x + border, y + border, color);
		}
	}
	return image.scaled(image.size() * scalingFactor);
}

Server::Server(QWidget *parent) : QWidget(parent), ui(new Ui::Server)
{
	qInfo() << "Initializing TCP server";

	ui->setupUi(this);
	ui->IPList->viewport()->setAutoFillBackground(false);
	// delete this when stop button is clicked
	connect(ui->stopButton, &QPushButton::clicked, this, &Server::destroyServer);
	clientConnection = nullptr;
	tcpServer = new QTcpServer(this);
	isGamepadConnected = false;

	// Initialize the executor with try-catch for better error handling
	switch (SettingsSingleton::instance().executorType())
	{
	case ExecutorType::GamepadExecutor:
		executor = std::make_unique<GamepadExecutor>();
		qInfo() << "GamepadExecutor initialized successfully";
		break;
	case ExecutorType::KeyboardMouseExecutor:
		executor = std::make_unique<KeyboardMouseExecutor>();
		qInfo() << "KeyboardMouseExecutor initialized successfully";
		break;
	default:
		qCritical() << "Unknown executor type";
	}

	initServer();

	qDebug() << "Server widget initialized";
}

Server::~Server()
{
	// IMPORTANT: clientConnection should not be accessed when the server is closed
	if (isGamepadConnected && clientConnection != nullptr)
	{
		clientConnection->close(); // Close clientConnection gracefully
		clientConnection = nullptr;
		isGamepadConnected = false;
	}
	tcpServer->close(); // And then close the server
	qInfo() << "Server stopped.";
	tcpServer->deleteLater();
	delete ui;
}

void Server::initServer()
{
	qInfo() << "Starting TCP server initialization";

	tcpServer->setListenBacklogSize(0);
	auto port = SettingsSingleton::instance().port();

	if (!tcpServer->listen(QHostAddress::AnyIPv4, port))
	{
		QMessageBox::critical(this,
							  tr("VGamepad Server"),
							  tr("Unable to start the server: %1.").arg(tcpServer->errorString()));
		close(); // Close the error dialog
		tcpServer->close();
		return;
	}
	QString message = tr("**Warning:** The server will stop if you close this window.\n\n");
	message += tr("The server is running on\n\nPort: `%1`\n\nAt the following IP Address(es):\n\n")
				   .arg(tcpServer->serverPort());
	const QList<QHostAddress> ipAddressesList = QNetworkInterface::allAddresses();
	for (const QHostAddress &entry : ipAddressesList)
	{
		if (entry.protocol() != QAbstractSocket::IPv4Protocol)
		{
			continue; // The server only listens on IPv4, so do not advertise other address families
		}
		if (entry.isGlobal())
		{
			ui->IPList->addItem(tr("%1").arg(entry.toString()));
			QLabel *QRWidget = new QLabel();
			QRWidget->setPixmap(QPixmap::fromImage(
				createQR(tr("%1:%2").arg(entry.toString()).arg(tcpServer->serverPort()))));
			ui->QRViewer->addWidget(QRWidget);
		}
	}
	if (ui->IPList->count() > 0)
	{
		// Select the first row
		ui->IPList->setCurrentRow(0);
		// And grab the focus
		ui->IPList->setFocus(Qt::OtherFocusReason);
	}
	ui->statusLabel->setText(message);
	connect(ui->IPList,
			&QListWidget::currentItemChanged,
			this,
			[this](QListWidgetItem *current, QListWidgetItem *)
			{
				if (current != nullptr)
				{
					ui->QRViewer->setCurrentIndex(ui->IPList->row(current));
				}
			});
	connect(tcpServer, &QTcpServer::newConnection, this, &Server::handleConnection);
	qInfo() << "Server started successfully on port:" << tcpServer->serverPort();
}

void Server::handleConnection()
{
	clientConnection = tcpServer->nextPendingConnection();
	// disable Nagle's algorithm to avoid delay and bunching of small packages
	clientConnection->setSocketOption(QAbstractSocket::LowDelayOption, 1);
	isGamepadConnected = true;
	QString connectionMessage;
	connectionMessage =
		tr("Connected to device at `%1 : %2`")
			.arg(clientConnection->peerAddress().toString(), QString::number(clientConnection->peerPort()));
	qInfo().noquote() << connectionMessage;
	ui->clientLabel->setText(connectionMessage);
	tcpServer->pauseAccepting();
	connect(clientConnection, &QAbstractSocket::disconnected, clientConnection, &QObject::deleteLater);
	connect(clientConnection,
			&QAbstractSocket::disconnected,
			this,
			[this]()
			{
				ui->clientLabel->setText(tr("No device connected"));
				qInfo() << "Device disconnected.";
				std::sort(requestIntervals.begin(), requestIntervals.end());
				const qsizetype intervalCount = requestIntervals.size();
				const double averageInterval =
					intervalCount > 0 ? static_cast<double>(std::accumulate(requestIntervals.begin(),
																			requestIntervals.end(),
																			qint64{0})) /
											intervalCount
									  : 0.0;
				qInfo() << "Average Request Interval" << averageInterval
						<< "ms, P50:" << percentile(requestIntervals, 50)
						<< "ms, P95:" << percentile(requestIntervals, 95)
						<< "ms, P99:" << percentile(requestIntervals, 99)
						<< "ms, Request Count:" << requestCount;
				requestIntervals.clear();
				requestCount = 0;
				lastRequestTimer.invalidate();
				isGamepadConnected = false;
				dataBuffer.clear(); // Drop stale bytes from the disconnected client
				tcpServer->resumeAccepting();
			});
	connect(clientConnection, &QAbstractSocket::readyRead, this, &Server::serveClient);

	qInfo() << "New client connection received";
}

void Server::serveClient()
{
#ifdef QT_DEBUG
	qDebug() << "Received: " << clientConnection->bytesAvailable() << "bytes";
#endif

	// Append new data to our buffer
	dataBuffer.append(clientConnection->readAll());

#ifdef QT_DEBUG
	qDebug() << "Buffer contents: " << dataBuffer;
#endif

	// Process as many complete packets as we have in the buffer
	while (!dataBuffer.isEmpty())
	{
		ParseResult result = parse_gamepad_state(dataBuffer.constData(), dataBuffer.size());

		if (!result.success)
		{
			switch (result.failure_reason)
			{
				using enum ParseResult::FailureReason;
			[[likely]] case IncompleteData:
				// Wait for more data
				break;
			case SchemaMismatch:
				qWarning() << "Schema mismatch detected in client data";
				dataBuffer.clear(); // Clear buffer to avoid cascading errors
				break;
			case DataTooLarge:
				qWarning() << "Client sent data that is too large to process";
				dataBuffer.clear(); // Clear buffer to avoid cascading errors
				break;
			[[unlikely]] default:
				qWarning() << "Unknown error occurred while parsing client data";
				dataBuffer.clear(); // Clear buffer to avoid cascading errors
				break;
			}
			break; // Exit the processing loop
		}

		// Process the gamepad reading
		requestCount++;
		if (lastRequestTimer.isValid())
		{
			requestIntervals.append(static_cast<int>(lastRequestTimer.restart()));
		}
		else
		{
			lastRequestTimer.start();
		}

		executor->inject_gamepad_state(result.reading);

		// Remove the processed data from the buffer
		dataBuffer.remove(0, result.bytes_consumed);

#ifdef QT_DEBUG
		qDebug() << "Consumed" << result.bytes_consumed
				 << "bytes, remaining buffer size:" << dataBuffer.size();
#endif
	}
}

void Server::destroyServer()
{
	emit navigateBack();
	this->deleteLater();
}
