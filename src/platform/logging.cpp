#include "logging.hpp"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QLoggingCategory>
#include <QMutex>
#include <QStandardPaths>
#include <QTextStream>
#include <QtGlobal>
#include <atomic>
#include <cstdlib>
#include <memory>

namespace
{

/**
 * @brief Maximum number of log files to try to create.
 * If all are in use, logging to file will be disabled.
 */
constexpr int maxLogFiles = 5;

QString defaultLogFilePath()
{
#if defined(QT_DEBUG) || defined(_WIN32)
	return QStringLiteral("virtualgamepad.log");
#elif defined(__linux__)
	return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
		   QStringLiteral("/virtualgamepad/virtualgamepad.log");
#else
#error "Unsupported platform"
#endif
}

int messageSeverity(QtMsgType type)
{
	// QtMsgType numeric order is not severity order (QtInfoMsg is 4).
	switch (type)
	{
	case QtDebugMsg:
		return 0;
	case QtInfoMsg:
		return 1;
	case QtWarningMsg:
		return 2;
	case QtCriticalMsg:
		return 3;
	case QtFatalMsg:
		return 4;
	}
	return 4;
}

int levelThreshold(LogLevel level)
{
	using enum LogLevel;
	switch (level)
	{
	case Debug:
		return 0;
	case Info:
		return 1;
	case Warning:
		return 2;
	case Critical:
		return 3;
	case Off:
		return 4;
	}
	return 1;
}

QString filterRulesFor(LogLevel level)
{
	using enum LogLevel;
	const auto flag = [](bool enabled)
	{
		return enabled ? QStringLiteral("true") : QStringLiteral("false");
	};
	const bool debug = level == Debug;
	const bool info = debug || level == Info;
	const bool warning = info || level == Warning;
	const bool critical = warning || level == Critical;
	// Restrict rules to Qt's default category so Qt-internal categories keep their own defaults.
	return QStringLiteral("default.debug=%1\ndefault.info=%2\ndefault.warning=%3\ndefault.critical=%4")
		.arg(flag(debug), flag(info), flag(warning), flag(critical));
}

} // namespace

struct LogSession::Impl
{
	QMutex mutex;
	QFile file;
	std::atomic<int> minSeverity{levelThreshold(LogLevel::Info)};
	QtMessageHandler previousHandler = nullptr;
	bool handlerInstalled = false;
	std::unique_ptr<QLockFile> lockFile;
	static Impl *active;

	Impl();
	~Impl();
	void setLevel(LogLevel level);
	static void handleMessage(QtMsgType type, const QMessageLogContext &context, const QString &msg);
};

LogSession::Impl *LogSession::Impl::active = nullptr;

LogSession::Impl::Impl()
{
	active = this;
	qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-ddTHH:mm:ss.zzz} %{pid} %{type}] %{message}"));
	setLevel(LogLevel::Info);

	const QString logFilePath = defaultLogFilePath();
	file.setFileName(logFilePath);

	// Try to find a free log file slot (virtualgamepad.1.log, virtualgamepad.2.log, etc.)
	const QFileInfo baseInfo(logFilePath);
	const QString baseName = baseInfo.completeBaseName();
	const QString suffix = baseInfo.suffix();
	// Use the directory from the configured path, or current dir if none specified
	QDir logDir = baseInfo.dir();
	logDir.mkpath(QStringLiteral(".")); // Ensure the directory exists

	for (int i = 1; i <= maxLogFiles; ++i)
	{
		const QString fileName = QStringLiteral("%1.%2.%3").arg(baseName).arg(i).arg(suffix);
		const QString fullPath = logDir.filePath(fileName);

		auto lock = std::make_unique<QLockFile>(fullPath + QStringLiteral(".lock"));
		lock->setStaleLockTime(0);
		if (lock->tryLock())
		{
			lockFile = std::move(lock);
			file.setFileName(fullPath);
			break;
		}
	}

	bool logFileOpened = false;
	if (lockFile)
	{
		logFileOpened =
			file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Unbuffered | QIODevice::Text);
	}
	else
	{
		qWarning() << "Failed to acquire lock for any log file slot (1-" << maxLogFiles
				   << "). "
					  "Logging to file disabled.";
	}

	qInfo() << "Log file path:" << QFileInfo(file).absoluteFilePath();

	if (logFileOpened)
	{
		previousHandler = qInstallMessageHandler(&Impl::handleMessage);
		handlerInstalled = true;
	}
	else
	{
		qWarning() << "Failed to open log file.";
	}
}

LogSession::Impl::~Impl()
{
	if (handlerInstalled)
	{
		qInstallMessageHandler(previousHandler);
		handlerInstalled = false;
		previousHandler = nullptr;
	}
	if (file.isOpen())
	{
		file.close();
		// Set permissions (allow non-admin users to read/write if run as admin)
		//! This does not modify ACLs, so the effectiveness can be limited
		// Needs more testing
		file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup |
							QFileDevice::WriteGroup | QFileDevice::ReadUser | QFileDevice::WriteUser);
	}
	lockFile.reset();
	if (active == this)
		active = nullptr;
}

void LogSession::Impl::setLevel(LogLevel level)
{
	minSeverity.store(levelThreshold(level));
	QLoggingCategory::setFilterRules(filterRulesFor(level));
}

void LogSession::Impl::handleMessage(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
	Impl *session = Impl::active;
	if (!session)
		return;
	if (type != QtFatalMsg && messageSeverity(type) < session->minSeverity.load())
		return;

	const QString text = qFormatLogMessage(type, context, msg);
	QMutexLocker locker(&session->mutex);
	QTextStream textStream(&session->file);
	textStream << text << Qt::endl;

	if (type == QtFatalMsg)
		std::abort();
}

std::optional<LogLevel> parseLogLevel(QStringView text)
{
	const QString value = text.toString();
	if (value.compare(QStringLiteral("debug"), Qt::CaseInsensitive) == 0)
		return LogLevel::Debug;
	if (value.compare(QStringLiteral("info"), Qt::CaseInsensitive) == 0)
		return LogLevel::Info;
	if (value.compare(QStringLiteral("warning"), Qt::CaseInsensitive) == 0)
		return LogLevel::Warning;
	if (value.compare(QStringLiteral("critical"), Qt::CaseInsensitive) == 0)
		return LogLevel::Critical;
	if (value.compare(QStringLiteral("off"), Qt::CaseInsensitive) == 0)
		return LogLevel::Off;
	return std::nullopt;
}

LogSession::LogSession() : impl_(std::make_unique<Impl>())
{
}

LogSession::~LogSession() = default;

void LogSession::setLevel(LogLevel level)
{
	impl_->setLevel(level);
}
