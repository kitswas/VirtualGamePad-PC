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
	QString label;
};

const std::array<ButtonWidgetEntry, KeymapProfile::kButtonCount> kButtonWidgets = {{
	{&Ui::Preferences::menumap, GamepadButtons_Menu, QStringLiteral("Menu")},
	{&Ui::Preferences::viewmap, GamepadButtons_View, QStringLiteral("View")},
	{&Ui::Preferences::amap, GamepadButtons_A, QStringLiteral("A")},
	{&Ui::Preferences::bmap, GamepadButtons_B, QStringLiteral("B")},
	{&Ui::Preferences::xmap, GamepadButtons_X, QStringLiteral("X")},
	{&Ui::Preferences::ymap, GamepadButtons_Y, QStringLiteral("Y")},
	{&Ui::Preferences::dupmap, GamepadButtons_DPadUp, QStringLiteral("DP\u2191")},
	{&Ui::Preferences::ddownmap, GamepadButtons_DPadDown, QStringLiteral("DP\u2193")},
	{&Ui::Preferences::dleftmap, GamepadButtons_DPadLeft, QStringLiteral("DP\u2190")},
	{&Ui::Preferences::drightmap, GamepadButtons_DPadRight, QStringLiteral("DP\u2192")},
	{&Ui::Preferences::Ltmap, GamepadButtons_LeftShoulder, QStringLiteral("LS")},
	{&Ui::Preferences::Rtmap, GamepadButtons_RightShoulder, QStringLiteral("RS")},
	{&Ui::Preferences::lthumbmap, GamepadButtons_LeftThumbstick, QStringLiteral("L3")},
	{&Ui::Preferences::rthumbmap, GamepadButtons_RightThumbstick, QStringLiteral("R3")},
}};

struct ThumbstickWidgetEntry
{
	QCheckBox *Ui::Preferences::*mouseMove;
	ButtonInputBox *Ui::Preferences::*up;
	ButtonInputBox *Ui::Preferences::*down;
	ButtonInputBox *Ui::Preferences::*left;
	ButtonInputBox *Ui::Preferences::*right;
};

const std::array<ThumbstickWidgetEntry, KeymapProfile::kThumbstickCount> kThumbstickWidgets = {{
	{&Ui::Preferences::leftThumbMouseMove,
	 &Ui::Preferences::leftThumbUpMap,
	 &Ui::Preferences::leftThumbDownMap,
	 &Ui::Preferences::leftThumbLeftMap,
	 &Ui::Preferences::leftThumbRightMap},
	{&Ui::Preferences::rightThumbMouseMove,
	 &Ui::Preferences::rightThumbUpMap,
	 &Ui::Preferences::rightThumbDownMap,
	 &Ui::Preferences::rightThumbLeftMap,
	 &Ui::Preferences::rightThumbRightMap},
}};

QString thumbstickDirectionLabel(Thumbstick thumbstick, ThumbstickDirection direction)
{
	QString label;
	label.append(thumbstick == Thumbstick_Left ? QLatin1Char('L') : QLatin1Char('R'));
	switch (direction)
	{
	case ThumbstickDirection::Up:
		label.append(QChar(0x2191));
		break;
	case ThumbstickDirection::Down:
		label.append(QChar(0x2193));
		break;
	case ThumbstickDirection::Left:
		label.append(QChar(0x2190));
		break;
	case ThumbstickDirection::Right:
		label.append(QChar(0x2192));
		break;
	}
	return label;
}

ButtonInputBox *keymapFieldForTarget(Ui::Preferences *ui, KeymapTarget target)
{
	switch (target.kind)
	{
	case KeymapTarget::Kind::Button:
		for (const auto &entry : kButtonWidgets)
		{
			if (entry.button == target.button)
				return ui->*entry.widget;
		}
		break;
	case KeymapTarget::Kind::ThumbstickDirection:
	{
		const std::size_t index = target.thumbstick == Thumbstick_Left ? 0 : 1;
		if (index < kThumbstickWidgets.size())
		{
			const auto &widgets = kThumbstickWidgets[index];
			switch (target.direction)
			{
			case ThumbstickDirection::Up:
				return ui->*widgets.up;
			case ThumbstickDirection::Down:
				return ui->*widgets.down;
			case ThumbstickDirection::Left:
				return ui->*widgets.left;
			case ThumbstickDirection::Right:
				return ui->*widgets.right;
			}
		}
		break;
	}
	case KeymapTarget::Kind::Trigger:
		return target.trigger == Trigger::Left ? ui->leftTriggerButtonMap : ui->rightTriggerButtonMap;
	}
	return nullptr;
}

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
	setup_keymap_diagram();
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

void Preferences::setup_keymap_diagram()
{
	connect(ui->keymapDiagram, &KeymapDiagram::targetActivated, this, &Preferences::focus_keymap_target);

	const auto connectField = [this](ButtonInputBox *field, KeymapTarget target)
	{
		connect(field, &ButtonInputBox::bindingChanged, this, &Preferences::refresh_keymap_diagram);
		connect(field,
				&ButtonInputBox::focusReceived,
				this,
				[this, target]
				{
					select_keymap_target(target);
				});
	};

	for (const auto &entry : kButtonWidgets)
		connectField(ui->*entry.widget, KeymapTarget::forButton(entry.button));

	for (std::size_t i = 0; i < kThumbstickWidgets.size(); ++i)
	{
		const Thumbstick thumbstick = static_cast<Thumbstick>(i);
		const auto &widgets = kThumbstickWidgets[i];
		connectField(ui->*widgets.up, KeymapTarget::forThumbstick(thumbstick, ThumbstickDirection::Up));
		connectField(ui->*widgets.down, KeymapTarget::forThumbstick(thumbstick, ThumbstickDirection::Down));
		connectField(ui->*widgets.left, KeymapTarget::forThumbstick(thumbstick, ThumbstickDirection::Left));
		connectField(ui->*widgets.right,
					 KeymapTarget::forThumbstick(thumbstick, ThumbstickDirection::Right));
	}

	connectField(ui->leftTriggerButtonMap, KeymapTarget::forTrigger(Trigger::Left));
	connectField(ui->rightTriggerButtonMap, KeymapTarget::forTrigger(Trigger::Right));
}

void Preferences::refresh_keymap_diagram()
{
	KeymapDiagramSnapshot snapshot;
	snapshot.selected = m_selectedTarget;

	const auto addItem = [&snapshot](ButtonInputBox *field, KeymapTarget target, const QString &label)
	{
		const InputBinding binding = field->binding();
		if (!binding.isBound())
			return;
		snapshot.items.push_back({target, label, binding});
	};

	for (const auto &entry : kButtonWidgets)
		addItem(ui->*entry.widget, KeymapTarget::forButton(entry.button), entry.label);

	for (std::size_t i = 0; i < kThumbstickWidgets.size(); ++i)
	{
		const Thumbstick thumbstick = static_cast<Thumbstick>(i);
		const auto &widgets = kThumbstickWidgets[i];
		const auto addThumbstickItem = [&](ButtonInputBox *field, ThumbstickDirection direction)
		{
			addItem(field,
					KeymapTarget::forThumbstick(thumbstick, direction),
					thumbstickDirectionLabel(thumbstick, direction));
		};
		addThumbstickItem(ui->*widgets.up, ThumbstickDirection::Up);
		addThumbstickItem(ui->*widgets.down, ThumbstickDirection::Down);
		addThumbstickItem(ui->*widgets.left, ThumbstickDirection::Left);
		addThumbstickItem(ui->*widgets.right, ThumbstickDirection::Right);
	}

	addItem(ui->leftTriggerButtonMap, KeymapTarget::forTrigger(Trigger::Left), QStringLiteral("LT"));
	addItem(ui->rightTriggerButtonMap, KeymapTarget::forTrigger(Trigger::Right), QStringLiteral("RT"));

	ui->keymapDiagram->setSnapshot(std::move(snapshot));
}

void Preferences::select_keymap_target(KeymapTarget target)
{
	m_selectedTarget = target;
	refresh_keymap_diagram();
}

void Preferences::focus_keymap_target(KeymapTarget target)
{
	m_selectedTarget = target;

	switch (target.kind)
	{
	case KeymapTarget::Kind::Button:
		ui->keymapTabWidget->setCurrentWidget(ui->buttonsTab);
		break;
	case KeymapTarget::Kind::ThumbstickDirection:
		ui->keymapTabWidget->setCurrentWidget(ui->thumbsticksTab);
		break;
	case KeymapTarget::Kind::Trigger:
		ui->keymapTabWidget->setCurrentWidget(ui->triggersTab);
		break;
	}

	refresh_keymap_diagram();

	if (ButtonInputBox *field = keymapFieldForTarget(ui, target))
	{
		field->setFocus(Qt::OtherFocusReason);
		field->selectAll();
	}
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
	if (!ok)
		return;

	qInfo() << "Creating new profile:" << profileName;

	// Ensure current UI values are captured by the draft profile.
	change_key_inputs();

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
	ui->profileComboBox->setCurrentText(profileName);
	currentProfile = profileName;
	QMessageBox::information(this,
							 "Profile Created",
							 "Profile '" + profileName + "' created. Press OK to save.");
}

void Preferences::delete_profile()
{
	QString profileName = ui->profileComboBox->currentText();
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
	ui->profileComboBox->blockSignals(true);
	ui->profileComboBox->setCurrentText(m_session.activeProfileName());
	currentProfile = m_session.activeProfileName();
	ui->profileComboBox->blockSignals(false);
	load_keys();
	QMessageBox::information(this,
							 "Profile Deleted",
							 "Profile '" + profileName + "' deleted. Press OK to save.");
}

void Preferences::profile_selection_changed(const QString &profileName)
{
	qDebug() << "Profile selection changed to:" << profileName;

	const ProfileChangeResult result = m_session.switchProfile(profileName);
	if (result != ProfileChangeResult::Ok)
	{
		if (result != ProfileChangeResult::EmptyName)
		{
			const QString message = profileChangeMessage(result, profileName, "load");
			qCritical() << "Failed to load profile:" << profileName << message;
			QMessageBox::warning(this, "Profile Error", message);
		}
		ui->profileComboBox->blockSignals(true);
		ui->profileComboBox->setCurrentText(currentProfile);
		ui->profileComboBox->blockSignals(false);
		return;
	}

	qInfo() << "Profile loaded into draft:" << profileName;
	currentProfile = profileName;
	load_keys();
}

void Preferences::load_thumbsticks()
{
	const auto &profile = m_session.activeProfile();
	for (std::size_t i = 0; i < kThumbstickWidgets.size(); ++i)
	{
		const auto &widgets = kThumbstickWidgets[i];
		const ThumbstickInput &input = profile.thumbstickInput(static_cast<Thumbstick>(i));
		(ui->*widgets.mouseMove)->setChecked(input.is_mouse_move);
		(ui->*widgets.up)->setBinding(input.up);
		(ui->*widgets.down)->setBinding(input.down);
		(ui->*widgets.left)->setBinding(input.left);
		(ui->*widgets.right)->setBinding(input.right);
	}
}

void Preferences::load_triggers()
{
	auto const &profile = m_session.activeProfile();

	// Left trigger
	const auto &leftTrigger = profile.triggerInput(Trigger::Left);
	ui->leftTriggerButtonMap->setBinding(leftTrigger.binding);
	ui->leftTriggerThreshold->setValue(SettingsSession::triggerThresholdPercent(leftTrigger.threshold));

	// Right trigger
	const auto &rightTrigger = profile.triggerInput(Trigger::Right);
	ui->rightTriggerButtonMap->setBinding(rightTrigger.binding);
	ui->rightTriggerThreshold->setValue(SettingsSession::triggerThresholdPercent(rightTrigger.threshold));
}

void Preferences::change_key_inputs()
{
	auto &profile = m_session.activeProfile();
	for (const auto &entry : kButtonWidgets)
		profile.setButtonBinding(entry.button, (ui->*entry.widget)->binding());
	change_thumbstick_inputs();
	change_trigger_inputs();
}

void Preferences::change_thumbstick_inputs()
{
	auto &profile = m_session.activeProfile();
	for (std::size_t i = 0; i < kThumbstickWidgets.size(); ++i)
	{
		const auto &widgets = kThumbstickWidgets[i];
		ThumbstickInput input;
		input.is_mouse_move = (ui->*widgets.mouseMove)->isChecked();
		input.up = (ui->*widgets.up)->binding();
		input.down = (ui->*widgets.down)->binding();
		input.left = (ui->*widgets.left)->binding();
		input.right = (ui->*widgets.right)->binding();
		profile.setThumbstickInput(static_cast<Thumbstick>(i), input);
	}
}

void Preferences::change_trigger_inputs()
{
	auto &profile = m_session.activeProfile();

	// Left trigger
	TriggerInput leftTrigger;
	leftTrigger.binding = ui->leftTriggerButtonMap->binding();
	leftTrigger.threshold = SettingsSession::triggerThresholdFromPercent(ui->leftTriggerThreshold->value());
	profile.setTriggerInput(Trigger::Left, leftTrigger);

	// Right trigger
	TriggerInput rightTrigger;
	rightTrigger.binding = ui->rightTriggerButtonMap->binding();
	rightTrigger.threshold =
		SettingsSession::triggerThresholdFromPercent(ui->rightTriggerThreshold->value());
	profile.setTriggerInput(Trigger::Right, rightTrigger);
}

/**
 * Loads button, thumbstick, and trigger mappings from the active draft profile
 * into the Preferences widgets.
 */
void Preferences::load_keys()
{
	m_selectedTarget.reset();
	const auto &profile = m_session.activeProfile();
	for (const auto &entry : kButtonWidgets)
		(ui->*entry.widget)->setBinding(profile.buttonBinding(entry.button));
	load_thumbsticks();
	load_triggers();
	refresh_keymap_diagram();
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
