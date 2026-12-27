#include "appdir.hpp"
#include "cli/command_line.hpp"
#include "platform/logging.hpp"
#include "platform/windows/console.hpp"
#include "ui/mainwindow.hpp"

#include <QApplication>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
#ifdef _WIN32
	// Attach to parent console if launched from terminal
	attachToParentConsole();
#endif

	LogSession logSession;
	qInfo() << "Launching app...";

	QApplication a(argc, argv);
	QApplication::setStyle(QStyleFactory::create("Fusion"));
	QApplication::setOrganizationName("kitswas");
	QApplication::setOrganizationDomain("io.github.kitswas");
	QApplication::setApplicationName("VirtualGamePad");
	QApplication::setDesktopFileName("io.github.kitswas.VirtualGamePad-PC");
	QApplication::setApplicationVersion(APP_VERSION);
	qInfo() << "Build mode:" << (isPortableMode() ? "PORTABLE" : "INSTALLABLE");
	qInfo() << "Config directory:" << getConfigDir();
	qInfo() << "Data directory:" << getDataDir();

	const CliOptions options = parseCommandLine(a);
	logSession.setLevel(options.logLevel);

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
