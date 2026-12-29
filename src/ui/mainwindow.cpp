#include "mainwindow.hpp"

#include "mainmenu.hpp"
#include "ui_mainwindow.h"

#include <memory>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>())
{
	qDebug() << "Initializing MainWindow";

	ui->setupUi(this);
	// QStackedWidget takes ownership on addWidget; keep only a non-owning reference for startServer().
	auto mainMenu = std::make_unique<MainMenu>(ui->stackedWidget);
	m_mainMenu = mainMenu.get();
	ui->stackedWidget->addWidget(mainMenu.release());

	qDebug() << "MainWindow initialized successfully";
}

MainWindow::~MainWindow()
{
	qDebug() << "Destroying MainWindow";
}

void MainWindow::startServer()
{
	m_mainMenu->triggerStart();
}
