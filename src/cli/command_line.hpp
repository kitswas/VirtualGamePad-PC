#pragma once

#include "platform/logging.hpp"

class QCoreApplication;

/**
 * @brief Command-line options that affect application startup.
 */
struct CliOptions
{
	bool startServer = false;
	LogLevel logLevel = LogLevel::Info;
};

/**
 * @brief Parse the command line into CliOptions.
 *
 * @note On --help, --version, or invalid arguments the parser prints the
 * message and exits the process; this function only returns on success.
 */
CliOptions parseCommandLine(const QCoreApplication &app);
