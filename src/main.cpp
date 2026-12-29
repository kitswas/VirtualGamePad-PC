#include "appdir.hpp"
#include "cli/command_line.hpp"
#include "platform/logging.hpp"
#include "platform/windows/console.hpp"
#include "ui/mainwindow.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
#ifdef _WIN32
	// Attach to parent console if launched from terminal
	attachToParentConsole();
#endif

	QCoreApplication::setOrganizationName("kitswas");
	QCoreApplication::setOrganizationDomain("io.github.kitswas");
	QCoreApplication::setApplicationName("VirtualGamePad");
	QCoreApplication::setApplicationVersion(APP_VERSION);

	const CliOptions options = parseCommandLine(argc, argv);

	QApplication a(argc, argv);
	QApplication::setStyle(QStyleFactory::create("Fusion"));
	QApplication::setDesktopFileName("io.github.kitswas.VirtualGamePad-PC");

	LogSession logSession(options.logLevel);
	qInfo() << "Launching app...";
	qInfo() << "Build mode:" << (isPortableMode() ? "PORTABLE" : "INSTALLABLE");
	qInfo() << "Config directory:" << getConfigDir();
	qInfo() << "Data directory:" << getDataDir();

	MainWindow w;
	w.show();
	if (options.startServer)
	{
		w.startServer();
	}
	qInfo() << "Application initialized successfully. Version:" << QApplication::applicationVersion();
	int result = QApplication::exec();
	qInfo() << "Application shutting down with exit code:" << result;

	return result;
}
