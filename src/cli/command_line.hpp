#pragma once

class QCoreApplication;

/**
 * @brief Command-line options that affect application startup.
 */
struct CliOptions
{
	bool startServer = false;
};

/**
 * @brief Parse the command line into CliOptions.
 *
 * @note On --help, --version, or invalid arguments the parser prints the
 * message and exits the process; this function only returns on success.
 */
CliOptions parseCommandLine(QCoreApplication &app);
