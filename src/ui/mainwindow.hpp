#pragma once

#include <QMainWindow>
#include <memory>

namespace Ui
{
class MainWindow;
}

class MainMenu;

class MainWindow final : public QMainWindow
{
	Q_OBJECT

  public:
	explicit MainWindow(QWidget *parent = nullptr);
	~MainWindow() override;

	void startServer();

  private:
	std::unique_ptr<Ui::MainWindow> ui;
	MainMenu *m_mainMenu = nullptr;
};
