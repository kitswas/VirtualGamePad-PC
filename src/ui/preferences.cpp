#include "preferences.hpp"

#include "../settings/gamepad_types.hpp"
#include "../settings/input_types.hpp"
#include "../settings/key_labels.hpp"
#include "../settings/settings_singleton.hpp"
#include "buttoninputbox.hpp"
#include "ui_preferences.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDebug>
#include <QDoubleSpinBox>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <array>

#if defined(__linux__) || defined(__unix__)
#include <unistd.h>
#endif

namespace
{
struct ButtonWidgetEntry
{
	ButtonInputBox *Ui::Preferences::*widget;
	GamepadButtons button;
};

constexpr std::array<ButtonWidgetEntry, KeymapProfile::kButtonCount> kButtonWidgets = {{
	{&Ui::Preferences::menumap, GamepadButtons_Menu},
	{&Ui::Preferences::viewmap, GamepadButtons_View},
	{&Ui::Preferences::amap, GamepadButtons_A},
	{&Ui::Preferences::bmap, GamepadButtons_B},
	{&Ui::Preferences::xmap, GamepadButtons_X},
	{&Ui::Preferences::ymap, GamepadButtons_Y},
	{&Ui::Preferences::dupmap, GamepadButtons_DPadUp},
	{&Ui::Preferences::ddownmap, GamepadButtons_DPadDown},
	{&Ui::Preferences::dleftmap, GamepadButtons_DPadLeft},
	{&Ui::Preferences::drightmap, GamepadButtons_DPadRight},
	{&Ui::Preferences::Ltmap, GamepadButtons_LeftShoulder},
	{&Ui::Preferences::Rtmap, GamepadButtons_RightShoulder},
	{&Ui::Preferences::lthumbmap, GamepadButtons_LeftThumbstick},
	{&Ui::Preferences::rthumbmap, GamepadButtons_RightThumbstick},
}};

template <typename Entries, typename Entry, typename Member, typename Canonical, typename KeyOf>
constexpr bool coversCanonical(const Entries &entries,
							   Member Entry::*member,
							   const Canonical &canonical,
							   KeyOf keyOf)
{
	for (const auto &item : canonical)
	{
		const auto key = keyOf(item);
		bool found = false;
		for (const auto &entry : entries)
			found = found || entry.*member == key;
		if (!found)
			return false;
	}
	return true;
}

static_assert(coversCanonical(kButtonWidgets,
							  &ButtonWidgetEntry::button,
							  kGamepadButtons,
							  [](const GamepadButtonInfo &info)
							  {
								  return info.button;
							  }),
			  "Every canonical GamepadButtons entry must have a matching preferences widget");

struct ThumbstickWidgetEntry
{
	Thumbstick thumbstick;
	QCheckBox *Ui::Preferences::*mouseMove;
	ButtonInputBox *Ui::Preferences::*up;
	ButtonInputBox *Ui::Preferences::*down;
	ButtonInputBox *Ui::Preferences::*left;
	ButtonInputBox *Ui::Preferences::*right;
};

constexpr std::array<ThumbstickWidgetEntry, KeymapProfile::kThumbstickCount> kThumbstickWidgets = {{
	{Thumbstick::Left,
	 &Ui::Preferences::leftThumbMouseMove,
	 &Ui::Preferences::leftThumbUpMap,
	 &Ui::Preferences::leftThumbDownMap,
	 &Ui::Preferences::leftThumbLeftMap,
	 &Ui::Preferences::leftThumbRightMap},
	{Thumbstick::Right,
	 &Ui::Preferences::rightThumbMouseMove,
	 &Ui::Preferences::rightThumbUpMap,
	 &Ui::Preferences::rightThumbDownMap,
	 &Ui::Preferences::rightThumbLeftMap,
	 &Ui::Preferences::rightThumbRightMap},
}};

static_assert(coversCanonical(kThumbstickWidgets,
							  &ThumbstickWidgetEntry::thumbstick,
							  kThumbstickOrder,
							  [](Thumbstick thumbstick)
							  {
								  return thumbstick;
							  }),
			  "Every canonical Thumbstick entry must have a matching preferences widget");

struct TriggerWidgetEntry
{
	Trigger trigger;
	ButtonInputBox *Ui::Preferences::*binding;
	QDoubleSpinBox *Ui::Preferences::*threshold;
};

constexpr std::array<TriggerWidgetEntry, KeymapProfile::kTriggerCount> kTriggerWidgets = {{
	{Trigger::Left, &Ui::Preferences::leftTriggerButtonMap, &Ui::Preferences::leftTriggerThreshold},
	{Trigger::Right, &Ui::Preferences::rightTriggerButtonMap, &Ui::Preferences::rightTriggerThreshold},
}};

static_assert(coversCanonical(kTriggerWidgets,
							  &TriggerWidgetEntry::trigger,
							  kTriggerOrder,
							  [](Trigger trigger)
							  {
								  return trigger;
							  }),
			  "Every canonical Trigger entry must have a matching preferences widget");

QString profileChangeMessage(ProfileChangeResult result, const QString &profileName, const QString &action)
{
	switch (result)
	{
	case ProfileChangeResult::EmptyName:
		return "Profile name cannot be empty.";
	case ProfileChangeResult::InvalidName:
		return "Profile name contains characters that are not allowed.";
	case ProfileChangeResult::AlreadyExists:
		return "A profile named '" + profileName + "' already exists.";
	case ProfileChangeResult::LastProfile:
		return "At least one profile must remain.";
	case ProfileChangeResult::NotFound:
		return "Profile '" + profileName + "' was not found.";
	case ProfileChangeResult::UnsavedChanges:
		return "Save or cancel current profile changes first.";
	case ProfileChangeResult::Failed:
		return "Failed to " + action + " profile '" + profileName + "'.";
	case ProfileChangeResult::Ok:
		break;
	}
	return {};
}
} // namespace

Preferences::Preferences(QWidget *parent)
	: QWidget(parent), ui(new Ui::Preferences), m_session(SettingsSingleton::instance().settingsFilePath(),
														  SettingsSingleton::instance().profilesDir())
{
	qDebug() << "Initializing Preferences dialog";

	ui->setupUi(this);
	for (ButtonInputBox *box : findChildren<ButtonInputBox *>())
		box->setLabels(&m_labels);
	ui->pointerSlider->adjustSize();
	ui->buttonBox->setCenterButtons(true);
	ui->executorNotesLabel->setOpenExternalLinks(true);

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

	setup_profile_management();
	connect_edit_signals();

	load_port();
	load_executor_type();
	{
		const QSignalBlocker blocker(ui->pointerSlider);
		ui->pointerSlider->setValue(m_session.mouseSensitivitySlider());
	}
	updateProfileControls();

	connect(
		ui->buttonBox,
		&QDialogButtonBox::accepted,
		this,
		[this]
		{
			const CommitResult result = m_session.commit();
			if (result.status == CommitStatus::RollbackFailed)
			{
				QMessageBox::critical(
					this,
					"Error",
					"Failed to save settings and restore previous files. Backups are retained at:\n" +
						result.backupDir);
				return;
			}
			if (result.status == CommitStatus::Failed)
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
	connect(ui->newProfileButton, &QPushButton::clicked, this, &Preferences::new_profile);
	connect(ui->deleteProfileButton, &QPushButton::clicked, this, &Preferences::delete_profile);
	connect(ui->profileComboBox,
			&QComboBox::currentTextChanged,
			this,
			&Preferences::profile_selection_changed);

	refresh_profile_list();
	load_keys();
	updateProfileControls();
}

void Preferences::refresh_profile_list()
{
	const QSignalBlocker blocker(ui->profileComboBox);
	ui->profileComboBox->clear();
	ui->profileComboBox->addItems(m_session.availableProfiles());
	ui->profileComboBox->setCurrentText(m_session.activeProfileName());
}

void Preferences::updateProfileControls()
{
	const bool dirty = m_session.isActiveProfileDirty();
	ui->profileComboBox->setEnabled(!dirty);
	ui->newProfileButton->setEnabled(!dirty);
	ui->deleteProfileButton->setEnabled(!dirty);
	ui->profileDirtyHint->setVisible(dirty);
}

void Preferences::connect_edit_signals()
{
	for (const auto &entry : kButtonWidgets)
	{
		connect(ui->*entry.widget,
				&ButtonInputBox::bindingChanged,
				this,
				[this, entry](const InputBinding &binding)
				{
					editProfile(
						[entry, binding](KeymapProfile &profile)
						{
							profile.setButtonBinding(entry.button, binding);
						});
				});
	}

	for (const auto &widgets : kThumbstickWidgets)
	{
		connect(ui->*widgets.mouseMove,
				&QCheckBox::toggled,
				this,
				[this, widgets](bool checked)
				{
					editProfile(
						[widgets, checked](KeymapProfile &profile)
						{
							ThumbstickInput input = profile.thumbstickInput(widgets.thumbstick);
							input.is_mouse_move = checked;
							profile.setThumbstickInput(widgets.thumbstick, input);
						});
				});

		auto connectDirection =
			[this, widgets](ButtonInputBox *Ui::Preferences::*widget, InputBinding ThumbstickInput::*field)
		{
			connect(ui->*widget,
					&ButtonInputBox::bindingChanged,
					this,
					[this, widgets, field](const InputBinding &binding)
					{
						editProfile(
							[widgets, field, binding](KeymapProfile &profile)
							{
								ThumbstickInput input = profile.thumbstickInput(widgets.thumbstick);
								input.*field = binding;
								profile.setThumbstickInput(widgets.thumbstick, input);
							});
					});
		};
		connectDirection(widgets.up, &ThumbstickInput::up);
		connectDirection(widgets.down, &ThumbstickInput::down);
		connectDirection(widgets.left, &ThumbstickInput::left);
		connectDirection(widgets.right, &ThumbstickInput::right);
	}

	for (const auto &entry : kTriggerWidgets)
	{
		connect(ui->*entry.binding,
				&ButtonInputBox::bindingChanged,
				this,
				[this, entry](const InputBinding &binding)
				{
					editProfile(
						[entry, binding](KeymapProfile &profile)
						{
							TriggerInput input = profile.triggerInput(entry.trigger);
							input.binding = binding;
							profile.setTriggerInput(entry.trigger, input);
						});
				});
		connect(ui->*entry.threshold,
				&QDoubleSpinBox::valueChanged,
				this,
				[this, entry](double value)
				{
					editProfile(
						[entry, value](KeymapProfile &profile)
						{
							TriggerInput input = profile.triggerInput(entry.trigger);
							input.threshold = SettingsSession::triggerThresholdFromPercent(value);
							profile.setTriggerInput(entry.trigger, input);
						});
				});
	}

	connect(ui->pointerSlider,
			&QSlider::valueChanged,
			this,
			[this](int value)
			{
				m_session.setMouseSensitivitySlider(value);
			});
	connect(ui->portSpinBox,
			&QSpinBox::valueChanged,
			this,
			[this](int value)
			{
				m_session.setPort(static_cast<quint16>(value));
			});
	connect(ui->gamepadExecutorRadio, &QRadioButton::toggled, this, &Preferences::executor_type_changed);
	connect(ui->keyboardMouseExecutorRadio,
			&QRadioButton::toggled,
			this,
			&Preferences::executor_type_changed);
}

void Preferences::new_profile()
{
	bool ok = false;
	const QString profileName =
		QInputDialog::getText(this, "New Profile", "Enter profile name:", QLineEdit::Normal, "", &ok);
	if (!ok)
		return;

	qInfo() << "Creating new profile:" << profileName;

	const ProfileChangeResult result = m_session.createProfile(profileName);
	if (result != ProfileChangeResult::Ok)
	{
		const QString message = profileChangeMessage(result, profileName, "create");
		if (result == ProfileChangeResult::AlreadyExists)
		{
			qWarning() << "Profile creation failed - profile already exists:" << profileName;
			QMessageBox::warning(this, "Profile Exists", message);
		}
		else
		{
			qCritical() << "Failed to create profile:" << profileName << message;
			QMessageBox::warning(this, "Profile Error", message);
		}
		return;
	}

	qInfo() << "Profile created in draft:" << profileName;
	refresh_profile_list();
	load_keys();
	updateProfileControls();
	QMessageBox::information(this,
							 "Profile Created",
							 "Profile '" + profileName + "' created. Press OK to save.");
}

void Preferences::delete_profile()
{
	const QString profileName = ui->profileComboBox->currentText();
	qInfo() << "Attempting to delete profile:" << profileName;

	// Confirm deletion
	QMessageBox::StandardButton reply;
	reply = QMessageBox::question(this,
								  "Delete Profile",
								  "Are you sure you want to delete profile '" + profileName + "'?",
								  QMessageBox::Yes | QMessageBox::No);
	if (reply != QMessageBox::Yes)
		return;

	const ProfileChangeResult result = m_session.deleteProfile(profileName);
	if (result != ProfileChangeResult::Ok)
	{
		const QString title =
			result == ProfileChangeResult::LastProfile ? "Cannot Delete" : "Profile Error";
		const QString message = profileChangeMessage(result, profileName, "delete");
		qCritical() << "Failed to delete profile:" << profileName << message;
		QMessageBox::warning(this, title, message);
		return;
	}

	qInfo() << "Profile marked for deletion:" << profileName;
	refresh_profile_list();
	load_keys();
	updateProfileControls();
	QMessageBox::information(this,
							 "Profile Deleted",
							 "Profile '" + profileName + "' deleted. Press OK to save.");
}

void Preferences::profile_selection_changed(const QString &profileName)
{
	qDebug() << "Profile selection changed to:" << profileName;
	if (profileName == m_session.activeProfileName())
		return;

	const ProfileChangeResult result = m_session.switchProfile(profileName);
	if (result != ProfileChangeResult::Ok)
	{
		if (result != ProfileChangeResult::EmptyName && result != ProfileChangeResult::UnsavedChanges)
		{
			const QString message = profileChangeMessage(result, profileName, "load");
			qCritical() << "Failed to load profile:" << profileName << message;
			QMessageBox::warning(this, "Profile Error", message);
		}
		refresh_profile_list();
		return;
	}

	qInfo() << "Profile loaded into draft:" << profileName;
	load_keys();
	updateProfileControls();
}

void Preferences::load_keys()
{
	const auto &profile = m_session.activeProfile();
	for (const auto &entry : kButtonWidgets)
		(ui->*entry.widget)->setBinding(profile.buttonBinding(entry.button));
	load_thumbsticks();
	load_triggers();
}

void Preferences::load_thumbsticks()
{
	const auto &profile = m_session.activeProfile();
	for (const auto &widgets : kThumbstickWidgets)
	{
		const ThumbstickInput &input = profile.thumbstickInput(widgets.thumbstick);
		QCheckBox *mouseMove = ui->*widgets.mouseMove;
		const QSignalBlocker blocker(mouseMove);
		mouseMove->setChecked(input.is_mouse_move);
		(ui->*widgets.up)->setBinding(input.up);
		(ui->*widgets.down)->setBinding(input.down);
		(ui->*widgets.left)->setBinding(input.left);
		(ui->*widgets.right)->setBinding(input.right);
	}
}

void Preferences::load_triggers()
{
	const auto &profile = m_session.activeProfile();
	for (const auto &entry : kTriggerWidgets)
	{
		const TriggerInput &input = profile.triggerInput(entry.trigger);
		(ui->*entry.binding)->setBinding(input.binding);
		QDoubleSpinBox *threshold = ui->*entry.threshold;
		const QSignalBlocker blocker(threshold);
		threshold->setValue(SettingsSession::triggerThresholdPercent(input.threshold));
	}
}

void Preferences::show_help()
{
	QString helpText = tr(R"(
Changes are saved to disk only when you press Ok.  
After editing a profile, press Ok to save or Cancel to discard before switching profiles.
Restore Defaults loads defaults for all settings (including the active profile).

The settings file is located at:  
[`%1`](file:///%1)

You can switch between different keymaps for different games using Profiles.  
You can share profiles with others by copying the files in the Profiles directory at:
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
	const QSignalBlocker blocker(ui->portSpinBox);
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
	load_port();
	load_executor_type();
	{
		const QSignalBlocker blocker(ui->pointerSlider);
		ui->pointerSlider->setValue(m_session.mouseSensitivitySlider());
	}
	updateProfileControls();

	QMessageBox::information(this,
							 "Defaults Restored",
							 "Default settings have been applied.\n"
							 "Press OK in the preferences dialog to save these changes.");
}

void Preferences::load_executor_type()
{
	const QSignalBlocker gamepadBlocker(ui->gamepadExecutorRadio);
	const QSignalBlocker keyboardMouseBlocker(ui->keyboardMouseExecutorRadio);
	const bool gamepad = m_session.executorType() == ExecutorType::GamepadExecutor;
	ui->gamepadExecutorRadio->setChecked(gamepad);
	ui->keyboardMouseExecutorRadio->setChecked(!gamepad);
	update_executor_notes();
}

void Preferences::executor_type_changed()
{
	m_session.setExecutorType(ui->gamepadExecutorRadio->isChecked() ? ExecutorType::GamepadExecutor
																	: ExecutorType::KeyboardMouseExecutor);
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
