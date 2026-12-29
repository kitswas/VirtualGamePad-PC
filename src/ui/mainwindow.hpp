#pragma once

#include "mainmenu.hpp"

#include <QMainWindow>
#include <memory>

namespace Ui
{
class MainWindow;
}

class MainWindow final : public QMainWindow
{
	Q_OBJECT

  public:
	explicit MainWindow(QWidget *parent = nullptr);
	~MainWindow() override;

	void startServer();

  private:
	std::unique_ptr<Ui::MainWindow> ui;
	// Destroyed before ui, so it leaves stackedWidget before Qt deletes it.
	MainMenu m_mainMenu;
};
