#pragma once

#include <QStackedWidget>
#include <QWidget>

namespace Ui
{
class MainMenu;
}

class MainMenu : public QWidget
{
	Q_OBJECT

  public:
	explicit MainMenu(QWidget *parent = nullptr);
	~MainMenu() override;

	void triggerStart();

  private slots:
	void launch_server();
	void launch_preferences();
	void launch_about();

  private:
	QStackedWidget *navigationStack() const;

	Ui::MainMenu *ui;
};
