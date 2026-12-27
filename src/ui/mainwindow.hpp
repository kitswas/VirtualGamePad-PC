#pragma once

#include <QMainWindow>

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
	Ui::MainWindow *ui;
	MainMenu *m_mainMenu;
};
