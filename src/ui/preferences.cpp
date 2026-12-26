#include "preferences.hpp"

#include "../settings/input_types.hpp"
#include "../settings/settings_singleton.hpp"
#include "buttoninputbox.hpp"
#include "ui_preferences.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QInputDialog>
#include <QMessageBox>
#include <QSlider>
#include <QStandardPaths>

#if defined(__linux__) || defined(__unix__)
#include <unistd.h>
#endif

Preferences::Preferences(QWidget *parent)
	: QWidget(parent), ui(new Ui::Preferences), m_session(SettingsSingleton::instance().settingsFilePath(),
														  SettingsSingleton::instance().profilesDir())
{
	qDebug() << "Initializing Preferences dialog";

	ui->setupUi(this);
	ui->pointerSlider->adjustSize();

	connect(ui->buttonBox,
			&QDialogButtonBox::rejected,
			this,
			[this]
			{
				emit navigateBack();
				this->deleteLater();
			});
	connect(ui->buttonBox, &QDialogButtonBox::helpRequested, this, &Preferences::show_help);
	connect(ui->buttonBox->button(QDialogButtonBox::RestoreDefaults),
			&QPushButton::clicked,
			this,
			&Preferences::restore_defaults);

	ui->buttonBox->setCenterButtons(true);
	ui->pointerSlider->setValue(m_session.mouseSensitivitySlider());
	ui->executorNotesLabel->setOpenExternalLinks(true);

	setup_profile_management();

	load_port();
	load_executor_type();

	// Connect executor type radio buttons
	connect(ui->gamepadExecutorRadio, &QRadioButton::toggled, this, &Preferences::executor_type_changed);
	connect(ui->keyboardMouseExecutorRadio,
			&QRadioButton::toggled,
			this,
			&Preferences::executor_type_changed);

	connect(
		ui->buttonBox,
		&QDialogButtonBox::accepted,
		this,
		[this]
		{
			change_key_inputs();
			m_session.setMouseSensitivitySlider(ui->pointerSlider->value());
			m_session.setPort(static_cast<quint16>(ui->portSpinBox->value()));
			m_session.setExecutorType(ui->gamepadExecutorRadio->isChecked()
										  ? ExecutorType::GamepadExecutor
										  : ExecutorType::KeyboardMouseExecutor);

			if (!m_session.commit())
			{
				QMessageBox::warning(this, "Error", "Failed to save settings. Check the log for details.");
				return;
			}

			SettingsSingleton::instance().apply(m_session);
			emit navigateBack();
			this->deleteLater();
		});
}

Preferences::~Preferences()
{
	delete ui;
}

void Preferences::setup_profile_management()
{
	// Connect buttons
	connect(ui->newProfileButton, &QPushButton::clicked, this, &Preferences::new_profile);
	connect(ui->deleteProfileButton, &QPushButton::clicked, this, &Preferences::delete_profile);
	connect(ui->profileComboBox,
			&QComboBox::currentTextChanged,
			this,
			&Preferences::profile_selection_changed);

	// Initialize with available profiles
	refresh_profile_list();

	// Set active profile
	currentProfile = m_session.activeProfileName();
	int currentProfileIndex = ui->profileComboBox->findText(
		currentProfile.isEmpty() ? SettingsSession::DEFAULT_PROFILE_NAME : currentProfile);
	if (currentProfileIndex >= 0)
	{
		ui->profileComboBox->setCurrentIndex(currentProfileIndex);
	}

	// Explicitly trigger the profile selection change to load the profile
	profile_selection_changed(ui->profileComboBox->currentText());
}

void Preferences::refresh_profile_list()
{
	ui->profileComboBox->blockSignals(true);
	ui->profileComboBox->clear();

	QStringList profiles = m_session.availableProfiles();
	ui->profileComboBox->addItems(profiles);

	ui->profileComboBox->blockSignals(false);
}

void Preferences::new_profile()
{
	bool ok;
	QString profileName =
		QInputDialog::getText(this, "New Profile", "Enter profile name:", QLineEdit::Normal, "", &ok);
	if (!ok || profileName.isEmpty())
		return;

	qInfo() << "Creating new profile:" << profileName;

	// Ensure current UI values are captured by the draft profile.
	change_key_inputs();

	switch (m_session.createProfile(profileName))
	{
	case ProfileChangeResult::Ok:
		qInfo() << "Profile created in draft:" << profileName;
		refresh_profile_list();
		ui->profileComboBox->setCurrentText(profileName);
		currentProfile = profileName;
		QMessageBox::information(this,
								 "Profile Created",
								 "Profile '" + profileName + "' created. Press OK to save.");
		break;
	case ProfileChangeResult::AlreadyExists:
		qWarning() << "Profile creation failed - profile already exists:" << profileName;
		QMessageBox::warning(this,
							 "Profile Exists",
							 "A profile with this name already exists. Please choose a different name.");
		break;
	default:
		qCritical() << "Failed to create profile:" << profileName;
		QMessageBox::warning(this, "Error", "Failed to create profile '" + profileName + "'");
		break;
	}
}

void Preferences::delete_profile()
{
	QString profileName = ui->profileComboBox->currentText();
	qInfo() << "Attempting to delete profile:" << profileName;

	if (profileName.isEmpty())
		return;

	// Confirm deletion
	QMessageBox::StandardButton reply;
	reply = QMessageBox::question(this,
								  "Delete Profile",
								  "Are you sure you want to delete profile '" + profileName + "'?",
								  QMessageBox::Yes | QMessageBox::No);
	if (reply != QMessageBox::Yes)
		return;

	switch (m_session.deleteProfile(profileName))
	{
	case ProfileChangeResult::Ok:
		qInfo() << "Profile marked for deletion:" << profileName;
		refresh_profile_list();
		ui->profileComboBox->blockSignals(true);
		ui->profileComboBox->setCurrentText(m_session.activeProfileName());
		currentProfile = m_session.activeProfileName();
		ui->profileComboBox->blockSignals(false);
		QMessageBox::information(this,
								 "Profile Deleted",
								 "Profile '" + profileName + "' deleted. Press OK to save.");
		break;
	case ProfileChangeResult::ActiveProfile:
		QMessageBox::warning(this,
							 "Cannot Delete",
							 "Cannot delete the active profile. Switch to another profile first.");
		break;
	case ProfileChangeResult::NotFound:
		QMessageBox::warning(this, "Error", "Failed to delete profile '" + profileName + "'");
		break;
	default:
		qCritical() << "Failed to delete profile:" << profileName;
		QMessageBox::warning(this, "Error", "Failed to delete profile '" + profileName + "'");
		break;
	}
}

void Preferences::profile_selection_changed(const QString &profileName)
{
	if (profileName.isEmpty())
		return;

	qDebug() << "Profile selection changed to:" << profileName;

	switch (m_session.switchProfile(profileName))
	{
	case ProfileChangeResult::Ok:
		qInfo() << "Profile loaded into draft:" << profileName;
		currentProfile = profileName;
		load_keys();
		break;
	default:
		qCritical() << "Failed to load profile:" << profileName;
		QMessageBox::warning(this, "Error", "Failed to load profile '" + profileName + "'");
		break;
	}
}

void Preferences::load_thumbsticks()
{
	auto const &profile = m_session.activeProfile();
	// Left thumbstick
	const auto &left = profile.thumbstickInput(Thumbstick_Left);
	ui->leftThumbMouseMove->setChecked(left.is_mouse_move);
	ui->leftThumbUpMap->setBinding(left.up);
	ui->leftThumbDownMap->setBinding(left.down);
	ui->leftThumbLeftMap->setBinding(left.left);
	ui->leftThumbRightMap->setBinding(left.right);

	// Right thumbstick
	const auto &right = profile.thumbstickInput(Thumbstick_Right);
	ui->rightThumbMouseMove->setChecked(right.is_mouse_move);
	ui->rightThumbUpMap->setBinding(right.up);
	ui->rightThumbDownMap->setBinding(right.down);
	ui->rightThumbLeftMap->setBinding(right.left);
	ui->rightThumbRightMap->setBinding(right.right);
}

void Preferences::load_triggers()
{
	auto const &profile = m_session.activeProfile();

	// Left trigger
	const auto &leftTrigger = profile.triggerInput(Trigger::Left);
	ui->leftTriggerButtonMap->setBinding(leftTrigger.binding);
	ui->leftTriggerThreshold->setValue(leftTrigger.threshold * 100.0); // Convert from [0.0-1.0] to [0-100]%

	// Right trigger
	const auto &rightTrigger = profile.triggerInput(Trigger::Right);
	ui->rightTriggerButtonMap->setBinding(rightTrigger.binding);
	ui->rightTriggerThreshold->setValue(rightTrigger.threshold *
										100.0); // Convert from [0.0-1.0] to [0-100]%
}

void Preferences::change_key_inputs()
{
	auto &profile = m_session.activeProfile();
	auto getBox = [&](ButtonInputBox const *box, GamepadButtons btn)
	{
		profile.setButtonBinding(btn, box->binding());
	};
	getBox(ui->xmap, GamepadButtons_X);
	getBox(ui->ymap, GamepadButtons_Y);
	getBox(ui->amap, GamepadButtons_A);
	getBox(ui->bmap, GamepadButtons_B);
	getBox(ui->Ltmap, GamepadButtons_LeftShoulder);
	getBox(ui->Rtmap, GamepadButtons_RightShoulder);
	getBox(ui->ddownmap, GamepadButtons_DPadDown);
	getBox(ui->dupmap, GamepadButtons_DPadUp);
	getBox(ui->drightmap, GamepadButtons_DPadRight);
	getBox(ui->dleftmap, GamepadButtons_DPadLeft);
	getBox(ui->viewmap, GamepadButtons_View);
	getBox(ui->menumap, GamepadButtons_Menu);
	getBox(ui->lthumbmap, GamepadButtons_LeftThumbstick);
	getBox(ui->rthumbmap, GamepadButtons_RightThumbstick);
	change_thumbstick_inputs();
	change_trigger_inputs();
}

void Preferences::change_thumbstick_inputs()
{
	auto &profile = m_session.activeProfile();
	// Left thumbstick
	ThumbstickInput left;
	left.is_mouse_move = ui->leftThumbMouseMove->isChecked();
	left.up = ui->leftThumbUpMap->binding();
	left.down = ui->leftThumbDownMap->binding();
	left.left = ui->leftThumbLeftMap->binding();
	left.right = ui->leftThumbRightMap->binding();
	profile.setThumbstickInput(Thumbstick_Left, left);

	// Right thumbstick
	ThumbstickInput right;
	right.is_mouse_move = ui->rightThumbMouseMove->isChecked();
	right.up = ui->rightThumbUpMap->binding();
	right.down = ui->rightThumbDownMap->binding();
	right.left = ui->rightThumbLeftMap->binding();
	right.right = ui->rightThumbRightMap->binding();
	profile.setThumbstickInput(Thumbstick_Right, right);
}

void Preferences::change_trigger_inputs()
{
	auto &profile = m_session.activeProfile();

	// Left trigger
	TriggerInput leftTrigger;
	leftTrigger.binding = ui->leftTriggerButtonMap->binding();
	// Convert from [0-100]% to [0.0-1.0]
	leftTrigger.threshold = static_cast<float>(ui->leftTriggerThreshold->value() / 100.0);
	profile.setTriggerInput(Trigger::Left, leftTrigger);

	// Right trigger
	TriggerInput rightTrigger;
	rightTrigger.binding = ui->rightTriggerButtonMap->binding();
	// Convert from [0-100]% to [0.0-1.0]
	rightTrigger.threshold = static_cast<float>(ui->rightTriggerThreshold->value() / 100.0);
	profile.setTriggerInput(Trigger::Right, rightTrigger);
}

/**
 * Displays the key to which each button is mapped to.
 * Saves the initial key maps in variables that can be changed later if user wants to.
 */
void Preferences::load_keys()
{
	auto const &profile = m_session.activeProfile();
	auto setBox = [&](ButtonInputBox *box, GamepadButtons btn)
	{
		box->setBinding(profile.buttonBinding(btn));
	};
	setBox(ui->xmap, GamepadButtons_X);
	setBox(ui->ymap, GamepadButtons_Y);
	setBox(ui->amap, GamepadButtons_A);
	setBox(ui->bmap, GamepadButtons_B);
	setBox(ui->Rtmap, GamepadButtons_RightShoulder);
	setBox(ui->Ltmap, GamepadButtons_LeftShoulder);
	setBox(ui->ddownmap, GamepadButtons_DPadDown);
	setBox(ui->dupmap, GamepadButtons_DPadUp);
	setBox(ui->drightmap, GamepadButtons_DPadRight);
	setBox(ui->dleftmap, GamepadButtons_DPadLeft);
	setBox(ui->viewmap, GamepadButtons_View);
	setBox(ui->menumap, GamepadButtons_Menu);
	setBox(ui->lthumbmap, GamepadButtons_LeftThumbstick);
	setBox(ui->rthumbmap, GamepadButtons_RightThumbstick);
	load_thumbsticks();
	load_triggers();
}

void Preferences::show_help()
{
	QString helpText = tr(R"(
Changes are saved to disk only when you press Ok.  
Restore Defaults loads defaults for all settings (including the active profile).

The settings file is located at:  
[`%1`](file:///%1)

You can switch between different keymaps for different games using Profiles.  
You can share profiles with others (same OS only) by copying the files in the Profiles directory at:  
[`%2`](file:///%2)
)")
						   .arg(m_session.settingsFilePath())
						   .arg(m_session.profilesDir());

	QMessageBox helpBox(this);
	helpBox.setWindowTitle("Preferences Help");
	helpBox.setIcon(QMessageBox::Icon::Information);

	helpBox.setText(helpText);
	helpBox.setTextFormat(Qt::TextFormat::MarkdownText);
	helpBox.setStandardButtons(QMessageBox::Ok);
	helpBox.exec();
}

void Preferences::load_port()
{
	ui->portSpinBox->setValue(m_session.port());
}

void Preferences::restore_defaults()
{
	// Show confirmation dialog
	QMessageBox::StandardButton reply;
	reply = QMessageBox::question(this,
								  "Restore Defaults",
								  "Are you sure you want to restore all settings to their default values?",
								  QMessageBox::Yes | QMessageBox::No);

	if (reply != QMessageBox::Yes)
		return;

	m_session.restoreDefaults();

	// Refresh UI from the draft defaults
	load_keys();
	ui->pointerSlider->setValue(m_session.mouseSensitivitySlider());
	load_port();
	load_executor_type();

	QMessageBox::information(this,
							 "Defaults Restored",
							 "Default settings have been applied.\n"
							 "Press OK in the preferences dialog to save these changes.");
}

void Preferences::load_executor_type()
{
	ExecutorType executorType = m_session.executorType();

	if (executorType == ExecutorType::GamepadExecutor)
	{
		ui->gamepadExecutorRadio->setChecked(true);
	}
	else
	{
		ui->keyboardMouseExecutorRadio->setChecked(true);
	}

	update_executor_notes();
}

void Preferences::executor_type_changed()
{
	update_executor_notes();
}

void Preferences::update_executor_notes()
{
	QString notes;

#if defined(__linux__)
	auto linux_common_notes =
		"Requires access to /dev/uinput. "
		"uinput kernel module must be loaded.\n"
		"\nQuick and dirty access (not recommended for security):\n"
		"- run the application with sudo\n"
		"- Or, `sudo chmod 666 /dev/uinput`\n"
		"\nRecommended way:\n"
		"1. Create the uinput group if it doesn't exist: sudo groupadd uinput\n"
		"2. Add your user to the uinput group: sudo usermod -aG uinput $USER\n"
		"3. Make it persistent with this command:\n"
		" ``` sudo sh -c 'echo KERNEL==\\\"uinput\\\", SUBSYSTEM==\\\"misc\\\", MODE=\\\"0660\\\", "
		"GROUP=\\\"uinput\\\" > /etc/udev/rules.d/99-uinput.rules' ```\n"
		"4. Log out and back in for the group changes to take effect.";

	// Test for access
	if (access("/dev/uinput", R_OK | W_OK) != 0)
	{
		notes = linux_common_notes;
	}
	else
	{
		notes = "RW access to /dev/uinput is available on this system. No action required.";
	}
#endif

	if (ui->gamepadExecutorRadio->isChecked())
	{
		// notes for GamepadExecutor
#ifdef _WIN32
		notes = "- Windows 10 or later\n"
				"- Administrator privileges\n"
				"- Enable [app sideloading (developer mode) in Settings](ms-settings:developers)\n"
				"- Creates a virtual gamepad device\n"
				"- **Experimental**: "
				"Known to crash at server launch. [Complain here for "
				"fix.](https://github.com/microsoft/microsoft-ui-xaml/issues/8639)";
#elif defined(__linux__)
#else
		notes = "Platform-specific notes apply for virtual gamepad creation.";
#endif
	}
	else
	{
		// notes for KeyboardMouseExecutor
#ifdef _WIN32
		notes = "- Windows 7 or later\n"
				"- No special privileges required\n"
				"- Simulates keyboard and mouse input\n"
				"- Uses configurable key mappings";
#elif defined(__linux__)
#else
		notes = "Simulates keyboard and mouse input using configurable key mappings.";
#endif
	}

	ui->executorNotesLabel->setTextInteractionFlags(Qt::TextInteractionFlag::TextBrowserInteraction);
	ui->executorNotesLabel->setText(notes);
}
