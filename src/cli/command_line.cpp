#include "command_line.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QStringList>
#include <QTextStream>
#include <cstdio>
#include <cstdlib>

CliOptions parseCommandLine(int argc, char *argv[])
{
	QStringList arguments;
	arguments.reserve(argc);
	for (int i = 0; i < argc; ++i)
		arguments.append(QString::fromLocal8Bit(argv[i]));

	QCommandLineParser parser;
	parser.setApplicationDescription(QCoreApplication::translate("main", "VirtualGamePad server"));
	const QCommandLineOption helpOption = parser.addHelpOption();
	const QCommandLineOption versionOption = parser.addVersionOption();

	QCommandLineOption startOption(
		QStringList{"start"},
		QCoreApplication::translate("main", "Start the server automatically after launch."));
	parser.addOption(startOption);

	QCommandLineOption logLevelOption(
		QStringList{"log-level"},
		QCoreApplication::translate(
			"main",
			"Minimum log severity written to the log file: debug, info, warning, critical, or off "
			"(default: info)."),
		QCoreApplication::translate("main", "level"));
	parser.addOption(logLevelOption);

	if (!parser.parse(arguments))
	{
		QTextStream err(stderr);
		err << QCoreApplication::applicationName() << ": " << parser.errorText() << '\n'
			<< parser.helpText() << Qt::flush;
		std::exit(EXIT_FAILURE);
	}
	if (parser.isSet(versionOption))
		parser.showVersion();
	if (parser.isSet(helpOption))
		parser.showHelp(EXIT_SUCCESS);

	CliOptions options;
	options.startServer = parser.isSet(startOption);
	if (parser.isSet(logLevelOption))
	{
		const QString value = parser.value(logLevelOption);
		const std::optional<LogLevel> level = parseLogLevel(value);
		if (!level)
		{
			QTextStream err(stderr);
			err << QCoreApplication::translate(
					   "main",
					   "Invalid value '%1' for option '--log-level'. Allowed values: debug, info, "
					   "warning, critical, off.")
					   .arg(value)
				<< '\n'
				<< parser.helpText() << Qt::flush;
			std::exit(EXIT_FAILURE);
		}
		options.logLevel = *level;
	}
	return options;
}
