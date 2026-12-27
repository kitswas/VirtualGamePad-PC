#pragma once

#include "../settings/key_labels.hpp"
#include "../settings/settings_session.hpp"

#include <QString>
#include <QWidget>
#include <utility>

QT_BEGIN_NAMESPACE
namespace Ui
{
class Preferences;
}
QT_END_NAMESPACE

class Preferences : public QWidget
{
	Q_OBJECT

  signals:
	void navigateBack();

  public:
	explicit Preferences(QWidget *parent = nullptr);
	~Preferences() override;

  private slots:
	void show_help();
	void new_profile();
	void delete_profile();
	void profile_selection_changed(const QString &profileName);
	void restore_defaults();
	void executor_type_changed();

  private:
	template <typename Edit> void editProfile(Edit &&edit)
	{
		m_session.editActiveProfile(std::forward<Edit>(edit));
		updateProfileControls();
	}

	void setup_profile_management();
	void refresh_profile_list();
	void updateProfileControls();
	void connect_edit_signals();
	void load_keys();
	void load_thumbsticks();
	void load_triggers();
	void load_port();
	void load_executor_type();
	void update_executor_notes();

	Ui::Preferences *ui;
	SettingsSession m_session;
	input_keys::KeyLabels m_labels;
};
