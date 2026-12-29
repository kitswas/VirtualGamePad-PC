#pragma once

#include <QStringView>
#include <optional>

/**
 * @brief Minimum severity written to the log file.
 */
enum class LogLevel
{
	Debug,
	Info,
	Warning,
	Critical,
	Off
};

/**
 * @brief Parse a log level name: debug, info, warning, critical, or off.
 *
 * Matching is case-insensitive. Returns std::nullopt for unknown names.
 */
std::optional<LogLevel> parseLogLevel(QStringView text);

/**
 * @brief Filter messages below @p level and update Qt logging rules.
 */
void setLogLevel(LogLevel level);

/**
 * @brief RAII session that captures Qt messages to a per-process log file slot.
 *
 * Construction sets the message pattern, applies the requested log level,
 * acquires the first free log file slot, and installs the message handler.
 * Destruction restores the previous handler, closes the file, sets its
 * permissions, and releases the lock.
 */
class LogSession
{
  public:
	explicit LogSession(LogLevel level);
	~LogSession();

	LogSession(const LogSession &) = delete;
	LogSession &operator=(const LogSession &) = delete;
};
