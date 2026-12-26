#include "keymap_profile.hpp"

#include <QDebug>
#include <QFile>
#include <QSettings>
#include <bit>
#include <exception>
#include <iterator>

#ifdef WIN32
#include <windows.h>
#elif defined(__linux__)
#include <linux/input.h>
#endif

namespace
{
constexpr std::size_t kButtonCount = 14;
constexpr std::size_t kThumbstickCount = 2;
constexpr std::size_t kTriggerCount = 2;

#if defined(WIN32)
constexpr InputKeyCode kKeyEnter = VK_RETURN;
constexpr InputKeyCode kKeyEscape = VK_ESCAPE;
constexpr InputKeyCode kKeyShift = VK_SHIFT;
constexpr InputKeyCode kKeyControl = VK_CONTROL;
constexpr InputKeyCode kKeyUp = VK_UP;
constexpr InputKeyCode kKeyDown = VK_DOWN;
constexpr InputKeyCode kKeyLeft = VK_LEFT;
constexpr InputKeyCode kKeyRight = VK_RIGHT;
constexpr InputKeyCode kKeyTab = VK_TAB;
constexpr InputKeyCode kKeyMenu = VK_APPS;
constexpr InputKeyCode kKeyW = 'W';
constexpr InputKeyCode kKeyS = 'S';
constexpr InputKeyCode kKeyA = 'A';
constexpr InputKeyCode kKeyD = 'D';
constexpr InputKeyCode kMouseLeft = VK_LBUTTON;
constexpr InputKeyCode kMouseRight = VK_RBUTTON;
constexpr const char *kLeftTriggerDefaultName = "Shift";
constexpr const char *kRightTriggerDefaultName = "Ctrl";
#elif defined(__linux__)
constexpr InputKeyCode kKeyEnter = KEY_ENTER;
constexpr InputKeyCode kKeyEscape = KEY_ESC;
constexpr InputKeyCode kKeyShift = KEY_LEFTSHIFT;
constexpr InputKeyCode kKeyControl = KEY_LEFTCTRL;
constexpr InputKeyCode kKeyUp = KEY_UP;
constexpr InputKeyCode kKeyDown = KEY_DOWN;
constexpr InputKeyCode kKeyLeft = KEY_LEFT;
constexpr InputKeyCode kKeyRight = KEY_RIGHT;
constexpr InputKeyCode kKeyTab = KEY_TAB;
constexpr InputKeyCode kKeyMenu = KEY_MENU;
constexpr InputKeyCode kKeyW = KEY_W;
constexpr InputKeyCode kKeyS = KEY_S;
constexpr InputKeyCode kKeyA = KEY_A;
constexpr InputKeyCode kKeyD = KEY_D;
constexpr InputKeyCode kMouseLeft = BTN_LEFT;
constexpr InputKeyCode kMouseRight = BTN_RIGHT;
constexpr const char *kLeftTriggerDefaultName = "Left Shift";
constexpr const char *kRightTriggerDefaultName = "Left Ctrl";
#endif

constexpr std::size_t buttonIndex(GamepadButtons button)
{
	const unsigned value = static_cast<unsigned>(button);
	if (value == 0 || (value & (value - 1)) != 0)
		return kButtonCount;
	const std::size_t index = static_cast<std::size_t>(std::countr_zero(value));
	return index < kButtonCount ? index : kButtonCount;
}

constexpr std::size_t thumbstickIndex(Thumbstick thumbstick)
{
	return static_cast<std::size_t>(thumbstick);
}

constexpr std::size_t triggerIndex(Trigger trigger)
{
	return trigger == Trigger::Left ? 0 : 1;
}

struct ButtonProfileEntry
{
	GamepadButtons button;
	const char *profileKey;
	const char *defaultDisplayName;
	InputKeyCode defaultVk;
};

constexpr ButtonProfileEntry kButtonTable[] = {
	{GamepadButtons_A, "A", "Enter", kKeyEnter},
	{GamepadButtons_B, "B", "Escape", kKeyEscape},
	{GamepadButtons_X, "X", "Shift", kKeyShift},
	{GamepadButtons_Y, "Y", "Ctrl", kKeyControl},
	{GamepadButtons_RightShoulder, "RS", "Right Click", kMouseRight},
	{GamepadButtons_LeftShoulder, "LS", "Left Click", kMouseLeft},
	{GamepadButtons_DPadDown, "DPADDOWN", "Down", kKeyDown},
	{GamepadButtons_DPadUp, "DPADUP", "Up", kKeyUp},
	{GamepadButtons_DPadRight, "DPADRIGHT", "Right", kKeyRight},
	{GamepadButtons_DPadLeft, "DPADLEFT", "Left", kKeyLeft},
	{GamepadButtons_View, "VIEW", "Tab", kKeyTab},
	{GamepadButtons_Menu, "MENU", "Menu", kKeyMenu},
	{GamepadButtons_LeftThumbstick, "LTHUMB", "Shift", kKeyShift},
	{GamepadButtons_RightThumbstick, "RTHUMB", "Ctrl", kKeyControl}};
static_assert(std::size(kButtonTable) == kButtonCount);

struct DirectionProfileEntry
{
	const char *key;
	const char *displayNameKey;
	const char *defaultDisplayName;
	InputKeyCode defaultVk;
};

struct ThumbstickProfileEntry
{
	Thumbstick thumbstick;
	const char *modeKey;
	DirectionProfileEntry up;
	DirectionProfileEntry down;
	DirectionProfileEntry left;
	DirectionProfileEntry right;
};

constexpr ThumbstickProfileEntry kThumbstickTable[] = {
	{Thumbstick_Left,
	 "thumbsticks/LeftThumbstickMode",
	 {"thumbsticks/LeftThumbstickUp", "thumbstick_display_names/LeftThumbstickUp", "W", kKeyW},
	 {"thumbsticks/LeftThumbstickDown", "thumbstick_display_names/LeftThumbstickDown", "S", kKeyS},
	 {"thumbsticks/LeftThumbstickLeft", "thumbstick_display_names/LeftThumbstickLeft", "A", kKeyA},
	 {"thumbsticks/LeftThumbstickRight", "thumbstick_display_names/LeftThumbstickRight", "D", kKeyD}},
	{Thumbstick_Right,
	 "thumbsticks/RightThumbstickMode",
	 {"thumbsticks/RightThumbstickUp", "thumbstick_display_names/RightThumbstickUp", "Up", kKeyUp},
	 {"thumbsticks/RightThumbstickDown", "thumbstick_display_names/RightThumbstickDown", "Down", kKeyDown},
	 {"thumbsticks/RightThumbstickLeft", "thumbstick_display_names/RightThumbstickLeft", "Left", kKeyLeft},
	 {"thumbsticks/RightThumbstickRight",
	  "thumbstick_display_names/RightThumbstickRight",
	  "Right",
	  kKeyRight}}};
static_assert(std::size(kThumbstickTable) == 2);

struct TriggerProfileEntry
{
	Trigger trigger;
	const char *key;
	const char *thresholdKey;
	const char *displayNameKey;
	const char *defaultDisplayName;
	InputKeyCode defaultVk;
};

constexpr float kDefaultTriggerThreshold = 0.5f;

constexpr TriggerProfileEntry kTriggerTable[] = {{Trigger::Left,
												  "triggers/LeftTriggerKey",
												  "triggers/LeftTriggerThreshold",
												  "trigger_display_names/LeftTrigger",
												  kLeftTriggerDefaultName,
												  kKeyShift},
												 {Trigger::Right,
												  "triggers/RightTriggerKey",
												  "triggers/RightTriggerThreshold",
												  "trigger_display_names/RightTrigger",
												  kRightTriggerDefaultName,
												  kKeyControl}};
static_assert(std::size(kTriggerTable) == 2);

ButtonInput defaultButtonBinding(const ButtonProfileEntry &entry)
{
	ButtonInput input;
	input.vk = entry.defaultVk;
	input.is_mouse_button = is_mouse_button(input.vk);
	input.displayName = entry.defaultDisplayName;
	return input;
}

void loadDirection(const QSettings &settings, const DirectionProfileEntry &entry, ButtonInput &out)
{
	out.vk = settings.value(QString(entry.key), entry.defaultVk).toUInt();
	out.is_mouse_button = out.vk != 0 && is_mouse_button(out.vk);
	out.displayName =
		out.vk != 0 ? settings.value(QString(entry.displayNameKey), entry.defaultDisplayName).toString()
					: QString();
}

void saveDirection(QSettings &settings, const DirectionProfileEntry &entry, const ButtonInput &input)
{
	settings.setValue(QString(entry.key), input.vk);
	settings.setValue(QString(entry.displayNameKey), input.displayName);
}

} // namespace

KeymapProfile::KeymapProfile()
{
	resetToDefaults();
}

bool KeymapProfile::load(const QString &profilePath)
{
	if (!QFile::exists(profilePath))
	{
		qInfo() << "Profile file" << profilePath << "does not exist. Loading defaults.";
		resetToDefaults();
		return false;
	}

	try
	{
		QSettings settings(profilePath, QSettings::IniFormat);
		if (settings.status() != QSettings::NoError)
		{
			qWarning() << "Failed to open keymap profile:" << profilePath;
			resetToDefaults();
			return false;
		}
		loadFromSettings(settings);
		return true;
	}
	catch (const std::exception &e)
	{
		qWarning() << "Error loading keymap profile" << profilePath << ":" << e.what()
				   << "Loading defaults.";
		resetToDefaults();
		return false;
	}
	catch (...)
	{
		qWarning() << "Error loading keymap profile" << profilePath << ". Loading defaults.";
		resetToDefaults();
		return false;
	}
}

bool KeymapProfile::save(const QString &profilePath) const
{
	QSettings settings(profilePath, QSettings::IniFormat);
	if (settings.status() != QSettings::NoError)
	{
		qWarning() << "Failed to open keymap profile for saving:" << profilePath;
		return false;
	}

	saveToSettings(settings);
	settings.sync();
	if (settings.status() != QSettings::NoError)
	{
		qWarning() << "Failed to save keymap profile:" << profilePath;
		return false;
	}
	return true;
}

const ButtonInput &KeymapProfile::buttonBinding(GamepadButtons button) const
{
	static const ButtonInput empty;
	const std::size_t index = buttonIndex(button);
	return index < kButtonCount ? m_buttons[index] : empty;
}

void KeymapProfile::setButtonBinding(GamepadButtons button, const ButtonInput &binding)
{
	const std::size_t index = buttonIndex(button);
	if (index >= kButtonCount)
		return;

	ButtonInput stored = binding;
	if (stored.vk == 0)
	{
		stored.is_mouse_button = false;
		stored.displayName.clear();
	}
	else
	{
		stored.is_mouse_button = is_mouse_button(stored.vk);
	}
	m_buttons[index] = stored;
}

const ThumbstickInput &KeymapProfile::thumbstickInput(Thumbstick thumbstick) const
{
	static const ThumbstickInput empty;
	const std::size_t index = thumbstickIndex(thumbstick);
	return index < kThumbstickCount ? m_thumbsticks[index] : empty;
}

void KeymapProfile::setThumbstickInput(Thumbstick thumbstick, const ThumbstickInput &input)
{
	const std::size_t index = thumbstickIndex(thumbstick);
	if (index < kThumbstickCount)
		m_thumbsticks[index] = input;
}

const TriggerInput &KeymapProfile::triggerInput(Trigger trigger) const
{
	static const TriggerInput empty;
	const std::size_t index = triggerIndex(trigger);
	return index < kTriggerCount ? m_triggers[index] : empty;
}

void KeymapProfile::setTriggerInput(Trigger trigger, const TriggerInput &input)
{
	const std::size_t index = triggerIndex(trigger);
	if (index < kTriggerCount)
		m_triggers[index] = input;
}

void KeymapProfile::resetToDefaults()
{
	m_buttons.fill(ButtonInput{});
	for (const auto &entry : kButtonTable)
		m_buttons[buttonIndex(entry.button)] = defaultButtonBinding(entry);

	m_thumbsticks.fill(ThumbstickInput{});
	for (const auto &entry : kThumbstickTable)
	{
		ThumbstickInput input;
		input.is_mouse_move = false;
		input.up = ButtonInput{entry.up.defaultVk,
							   is_mouse_button(entry.up.defaultVk),
							   entry.up.defaultDisplayName};
		input.down = ButtonInput{entry.down.defaultVk,
								 is_mouse_button(entry.down.defaultVk),
								 entry.down.defaultDisplayName};
		input.left = ButtonInput{entry.left.defaultVk,
								 is_mouse_button(entry.left.defaultVk),
								 entry.left.defaultDisplayName};
		input.right = ButtonInput{entry.right.defaultVk,
								  is_mouse_button(entry.right.defaultVk),
								  entry.right.defaultDisplayName};
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	m_triggers.fill(TriggerInput{});
	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.button_input =
			ButtonInput{entry.defaultVk, is_mouse_button(entry.defaultVk), entry.defaultDisplayName};
		input.threshold = kDefaultTriggerThreshold;
		m_triggers[triggerIndex(entry.trigger)] = input;
	}
}

void KeymapProfile::loadFromSettings(QSettings const &settings)
{
	qDebug() << "Loading mappings from profile:" << settings.fileName();

	for (const auto &entry : kButtonTable)
	{
		ButtonInput input;
		input.vk = settings.value(QString("buttons/") + entry.profileKey, entry.defaultVk).toUInt();
		input.is_mouse_button = input.vk != 0 && is_mouse_button(input.vk);
		input.displayName = input.vk != 0 ? settings
												.value(QString("button_display_names/") + entry.profileKey,
													   entry.defaultDisplayName)
												.toString()
										  : QString();
		m_buttons[buttonIndex(entry.button)] = input;
	}

	for (const auto &entry : kThumbstickTable)
	{
		ThumbstickInput input;
		input.is_mouse_move = settings.value(QString(entry.modeKey), false).toBool();
		loadDirection(settings, entry.up, input.up);
		loadDirection(settings, entry.down, input.down);
		loadDirection(settings, entry.left, input.left);
		loadDirection(settings, entry.right, input.right);
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.button_input.vk = settings.value(QString(entry.key), entry.defaultVk).toUInt();
		input.button_input.is_mouse_button =
			input.button_input.vk != 0 && is_mouse_button(input.button_input.vk);
		input.button_input.displayName =
			input.button_input.vk != 0
				? settings.value(QString(entry.displayNameKey), entry.defaultDisplayName).toString()
				: QString();
		input.threshold = settings.value(QString(entry.thresholdKey), kDefaultTriggerThreshold).toFloat();
		m_triggers[triggerIndex(entry.trigger)] = input;
	}
}

void KeymapProfile::saveToSettings(QSettings &settings) const
{
	qDebug() << "Saving mappings to profile:" << settings.fileName();

	// Clear existing sections to ensure clean save
	settings.remove("buttons");
	settings.remove("button_display_names");
	settings.remove("thumbsticks");
	settings.remove("thumbstick_display_names");
	settings.remove("triggers");
	settings.remove("trigger_display_names");

	for (const auto &entry : kButtonTable)
	{
		const ButtonInput &input = m_buttons[buttonIndex(entry.button)];
		settings.setValue(QString("buttons/") + entry.profileKey, input.vk);
		settings.setValue(QString("button_display_names/") + entry.profileKey, input.displayName);
	}

	for (const auto &entry : kThumbstickTable)
	{
		const ThumbstickInput &input = m_thumbsticks[thumbstickIndex(entry.thumbstick)];
		settings.setValue(QString(entry.modeKey), input.is_mouse_move);
		saveDirection(settings, entry.up, input.up);
		saveDirection(settings, entry.down, input.down);
		saveDirection(settings, entry.left, input.left);
		saveDirection(settings, entry.right, input.right);
	}

	for (const auto &entry : kTriggerTable)
	{
		const TriggerInput &input = m_triggers[triggerIndex(entry.trigger)];
		settings.setValue(QString(entry.key), input.button_input.vk);
		settings.setValue(QString(entry.thresholdKey), input.threshold);
		settings.setValue(QString(entry.displayNameKey), input.button_input.displayName);
	}
}
