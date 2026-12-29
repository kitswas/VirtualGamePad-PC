#pragma once

#include <QStringView>
#include <memory>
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
 * @brief RAII session that captures Qt messages to a rotating log file.
 *
 * Construction sets the message pattern, filters output at Info level,
 * acquires the first free log file slot, and installs the message handler.
 * Destruction restores the previous handler, closes the file, sets its
 * permissions, and releases the lock.
 */
class LogSession
{
  public:
	LogSession();
	~LogSession();

	LogSession(const LogSession &) = delete;
	LogSession &operator=(const LogSession &) = delete;

	/**
	 * @brief Filter messages below @p level and update Qt logging rules.
	 */
	void setLevel(LogLevel level);

  private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};
