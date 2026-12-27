#include "mainwindow.hpp"

#include "mainmenu.hpp"
#include "ui_mainwindow.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
	qDebug() << "Initializing MainWindow";

	ui->setupUi(this);
	m_mainMenu = new MainMenu(ui->stackedWidget);
	ui->stackedWidget->addWidget(m_mainMenu);

	qDebug() << "MainWindow initialized successfully";
}

MainWindow::~MainWindow()
{
	qDebug() << "Destroying MainWindow";
	delete ui;
}

void MainWindow::startServer()
{
	m_mainMenu->triggerStart();
}
