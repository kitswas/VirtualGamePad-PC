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
	switch (level)
	{
	case LogLevel::Debug:
		return 0;
	case LogLevel::Info:
		return 1;
	case LogLevel::Warning:
		return 2;
	case LogLevel::Critical:
		return 3;
	case LogLevel::Off:
		return 4;
	}
	return 1;
}

QString filterRulesFor(LogLevel level)
{
	const auto flag = [](bool enabled)
	{
		return enabled ? QStringLiteral("true") : QStringLiteral("false");
	};
	const bool debug = level == LogLevel::Debug;
	const bool info = debug || level == LogLevel::Info;
	const bool warning = info || level == LogLevel::Warning;
	const bool critical = warning || level == LogLevel::Critical;
	// Restrict rules to Qt's default category so Qt-internal categories keep their own defaults.
	return QStringLiteral("default.debug=%1\ndefault.info=%2\ndefault.warning=%3\ndefault.critical=%4")
		.arg(flag(debug), flag(info), flag(warning), flag(critical));
}

struct LogState
{
	QMutex mutex;
	QFile file;
	std::atomic<int> minSeverity{levelThreshold(LogLevel::Info)};
	QtMessageHandler previousHandler = nullptr;
	bool handlerInstalled = false;
	std::unique_ptr<QLockFile> lockFile;
};

LogState &state()
{
	static LogState logState;
	return logState;
}

void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
	LogState &s = state();
	if (type != QtFatalMsg && messageSeverity(type) < s.minSeverity.load(std::memory_order_relaxed))
	{
		return;
	}

	const QString text = qFormatLogMessage(type, context, msg);
	QMutexLocker locker(&s.mutex);
	QTextStream textStream(&s.file);
	textStream << text << Qt::endl;

	if (type == QtFatalMsg)
	{
		std::abort();
	}
}

} // namespace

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

LogSession::LogSession()
{
	LogState &s = state();
	qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-ddTHH:mm:ss.zzz} %{pid} %{type}] %{message}"));
	setLevel(LogLevel::Info);

	const QString logFilePath = defaultLogFilePath();
	s.file.setFileName(logFilePath);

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
			s.lockFile = std::move(lock);
			s.file.setFileName(fullPath);
			break;
		}
	}

	bool logFileOpened = false;
	if (s.lockFile)
	{
		logFileOpened = s.file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Unbuffered |
									QIODevice::Text);
	}
	else
	{
		qWarning() << "Failed to acquire lock for any log file slot (1-" << maxLogFiles
				   << "). "
					  "Logging to file disabled.";
	}

	qInfo() << "Log file path:" << QFileInfo(s.file).absoluteFilePath();

	if (logFileOpened)
	{
		s.previousHandler = qInstallMessageHandler(messageHandler);
		s.handlerInstalled = true;
	}
	else
	{
		qWarning() << "Failed to open log file.";
	}
}

LogSession::~LogSession()
{
	LogState &s = state();
	if (s.handlerInstalled)
	{
		qInstallMessageHandler(s.previousHandler);
		s.handlerInstalled = false;
		s.previousHandler = nullptr;
	}
	if (s.file.isOpen())
	{
		s.file.close();
		// Set permissions (allow non-admin users to read/write if run as admin)
		//! This does not modify ACLs, so the effectiveness can be limited
		// Needs more testing
		s.file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup |
							  QFileDevice::WriteGroup | QFileDevice::ReadUser | QFileDevice::WriteUser);
	}
	s.lockFile.reset();
}

void LogSession::setLevel(LogLevel level)
{
	state().minSeverity.store(levelThreshold(level), std::memory_order_relaxed);
	QLoggingCategory::setFilterRules(filterRulesFor(level));
}
