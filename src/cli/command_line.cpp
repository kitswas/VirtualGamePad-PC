#include "command_line.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QStringList>

CliOptions parseCommandLine(QCoreApplication &app)
{
	QCommandLineParser parser;
	parser.setApplicationDescription(QCoreApplication::translate("main", "VirtualGamePad server"));
	parser.addHelpOption();
	parser.addVersionOption();

	QCommandLineOption startOption(
		QStringList{"start"},
		QCoreApplication::translate("main", "Start the server automatically after launch."));
	parser.addOption(startOption);

	parser.process(app);

	CliOptions options;
	options.startServer = parser.isSet(startOption);
	return options;
}
