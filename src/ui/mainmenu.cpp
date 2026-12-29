#include "mainmenu.hpp"

#include "../networking/server.hpp"
#include "about.hpp"
#include "helphint.hpp"
#include "preferences.hpp"
#include "ui_mainmenu.h"

#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>

MainMenu::MainMenu(QStackedWidget *parent) : QWidget(parent), ui(new Ui::MainMenu), stack(parent)
{
	ui->setupUi(this);
	ui->startRow->setStretch(0, 1);
	ui->startHint->setHelpText(tr("Attempts to start the server on the given Port."));
	connect(ui->settingsButton, &QPushButton::pressed, this, &MainMenu::launch_preferences);
	connect(ui->startButton, &QPushButton::pressed, this, &MainMenu::launch_server);
	connect(ui->pushButton_About, &QPushButton::clicked, this, &MainMenu::launch_about);
}

MainMenu::~MainMenu()
{
	delete ui;
}

void MainMenu::triggerStart()
{
	// Server launch is connected to pressed; click() emits the same signals as a user click.
	ui->startButton->click();
}

void MainMenu::launch_server()
{
	qInfo() << "Launching server from main menu";

	try
	{
		auto *server = new Server(stack);
		stack->addWidget(server);
		stack->setCurrentWidget(server);
		// When server is closed, switch back to main menu
		connect(server,
				&Server::navigateBack,
				this,
				[this]()
				{
					stack->setCurrentWidget(this);
				});
	}
	catch (const std::exception &e)
	{
		qCritical() << "Failed to launch server:" << e.what();
		QMessageBox::critical(this, tr("Error"), tr("Failed to launch server: %1").arg(e.what()));
	}
}

void MainMenu::launch_preferences()
{
	qInfo() << "Opening preferences dialog";

	auto *preferences = new Preferences();
	stack->addWidget(preferences);
	stack->setCurrentWidget(preferences);
	// When preferences is closed, switch back to main menu
	connect(preferences,
			&Preferences::navigateBack,
			this,
			[this]()
			{
				stack->setCurrentWidget(this);
			});
}

void MainMenu::launch_about()
{
	qDebug() << "Opening about dialog";

	auto *about = new About();
	stack->addWidget(about);
	stack->setCurrentWidget(about);
	// When about is closed, switch back to main menu
	connect(about,
			&About::navigateBack,
			this,
			[this]()
			{
				stack->setCurrentWidget(this);
			});
}
