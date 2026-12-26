#include "keymap_profile.hpp"

#include <QDebug>
#include <QFile>
#include <QSettings>
#include <algorithm>
#include <bit>
#include <cmath>
#include <exception>
#include <iterator>

#ifdef WIN32
#include <windows.h>
#elif defined(__linux__)
#include <linux/input.h>
#endif

namespace
{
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
		return KeymapProfile::kButtonCount;
	const std::size_t index = static_cast<std::size_t>(std::countr_zero(value));
	return index < KeymapProfile::kButtonCount ? index : KeymapProfile::kButtonCount;
}

constexpr std::size_t thumbstickIndex(Thumbstick thumbstick)
{
	return static_cast<std::size_t>(thumbstick);
}

constexpr std::size_t triggerIndex(Trigger trigger)
{
	if (trigger == Trigger::Left)
		return 0;
	if (trigger == Trigger::Right)
		return 1;
	return KeymapProfile::kTriggerCount;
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
static_assert(std::size(kButtonTable) == KeymapProfile::kButtonCount);

struct DirectionProfileEntry
{
	const char *key;
	const char *displayNameKey;
	const char *defaultDisplayName;
	InputKeyCode defaultVk;
};

constexpr std::size_t kDirectionCount = 4;

struct ThumbstickProfileEntry
{
	Thumbstick thumbstick;
	const char *modeKey;
	std::array<DirectionProfileEntry, kDirectionCount> directions;
};

constexpr ThumbstickProfileEntry kThumbstickTable[] = {
	{Thumbstick_Left,
	 "thumbsticks/LeftThumbstickMode",
	 {DirectionProfileEntry{"thumbsticks/LeftThumbstickUp",
							"thumbstick_display_names/LeftThumbstickUp",
							"W",
							kKeyW},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickDown",
							"thumbstick_display_names/LeftThumbstickDown",
							"S",
							kKeyS},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickLeft",
							"thumbstick_display_names/LeftThumbstickLeft",
							"A",
							kKeyA},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickRight",
							"thumbstick_display_names/LeftThumbstickRight",
							"D",
							kKeyD}}},
	{Thumbstick_Right,
	 "thumbsticks/RightThumbstickMode",
	 {DirectionProfileEntry{"thumbsticks/RightThumbstickUp",
							"thumbstick_display_names/RightThumbstickUp",
							"Up",
							kKeyUp},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickDown",
							"thumbstick_display_names/RightThumbstickDown",
							"Down",
							kKeyDown},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickLeft",
							"thumbstick_display_names/RightThumbstickLeft",
							"Left",
							kKeyLeft},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickRight",
							"thumbstick_display_names/RightThumbstickRight",
							"Right",
							kKeyRight}}}};
static_assert(std::size(kThumbstickTable) == KeymapProfile::kThumbstickCount);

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
static_assert(std::size(kTriggerTable) == KeymapProfile::kTriggerCount);

InputBinding defaultBindingFor(InputKeyCode nativeCode, const char *displayName)
{
	if (nativeCode == 0)
		return {};
	if (MouseButton button = mouseButtonFromNativeCode(nativeCode); button != MouseButton::None)
		return mouseBinding(button, displayName);
	return keyBinding(nativeCode, displayName);
}

InputBinding defaultButtonBinding(const ButtonProfileEntry &entry)
{
	return defaultBindingFor(entry.defaultVk, entry.defaultDisplayName);
}

InputBinding loadBinding(const QSettings &settings,
						 const QString &valueKey,
						 const QString &displayNameKey,
						 const char *defaultDisplayName,
						 const InputBinding &defaultValue)
{
	const quint32 stored = settings.value(valueKey, encodeBinding(defaultValue)).toUInt();
	InputBinding binding = decodeBinding(stored);
	if (stored != 0 && !binding.isBound())
	{
		qWarning() << "Invalid binding in profile entry" << valueKey << ":" << stored << "- using default";
		binding = defaultValue;
	}
	if (!binding.isBound())
		return {};
	binding.displayName = settings.value(displayNameKey, defaultDisplayName).toString();
	return binding;
}

void saveBinding(QSettings &settings,
				 const QString &valueKey,
				 const QString &displayNameKey,
				 const InputBinding &binding)
{
	settings.setValue(valueKey, encodeBinding(binding));
	settings.setValue(displayNameKey, binding.displayName);
}

void loadDirection(const QSettings &settings, const DirectionProfileEntry &entry, InputBinding &out)
{
	const InputBinding defaultValue = defaultBindingFor(entry.defaultVk, entry.defaultDisplayName);
	out = loadBinding(settings,
					  QString(entry.key),
					  QString(entry.displayNameKey),
					  entry.defaultDisplayName,
					  defaultValue);
}

void saveDirection(QSettings &settings, const DirectionProfileEntry &entry, const InputBinding &input)
{
	saveBinding(settings, QString(entry.key), QString(entry.displayNameKey), input);
}

constexpr std::array<InputBinding ThumbstickInput::*, kDirectionCount> kDirectionMembers =
	{&ThumbstickInput::up, &ThumbstickInput::down, &ThumbstickInput::left, &ThumbstickInput::right};

float validateThreshold(float value, float fallback)
{
	if (!std::isfinite(value))
		return fallback;
	return std::clamp(value, 0.0f, 1.0f);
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

const InputBinding &KeymapProfile::buttonBinding(GamepadButtons button) const
{
	static const InputBinding empty;
	const std::size_t index = buttonIndex(button);
	return index < KeymapProfile::kButtonCount ? m_buttons[index] : empty;
}

void KeymapProfile::setButtonBinding(GamepadButtons button, const InputBinding &binding)
{
	const std::size_t index = buttonIndex(button);
	if (index >= KeymapProfile::kButtonCount)
		return;

	if (!binding.isBound())
	{
		m_buttons[index] = {};
		return;
	}
	m_buttons[index] = binding;
}

const ThumbstickInput &KeymapProfile::thumbstickInput(Thumbstick thumbstick) const
{
	static const ThumbstickInput empty;
	const std::size_t index = thumbstickIndex(thumbstick);
	return index < KeymapProfile::kThumbstickCount ? m_thumbsticks[index] : empty;
}

void KeymapProfile::setThumbstickInput(Thumbstick thumbstick, const ThumbstickInput &input)
{
	const std::size_t index = thumbstickIndex(thumbstick);
	if (index < KeymapProfile::kThumbstickCount)
		m_thumbsticks[index] = input;
}

const TriggerInput &KeymapProfile::triggerInput(Trigger trigger) const
{
	static const TriggerInput empty;
	const std::size_t index = triggerIndex(trigger);
	return index < KeymapProfile::kTriggerCount ? m_triggers[index] : empty;
}

void KeymapProfile::setTriggerInput(Trigger trigger, const TriggerInput &input)
{
	const std::size_t index = triggerIndex(trigger);
	if (index >= KeymapProfile::kTriggerCount)
		return;
	TriggerInput stored = input;
	stored.threshold = validateThreshold(stored.threshold, kDefaultTriggerThreshold);
	m_triggers[index] = stored;
}

void KeymapProfile::resetToDefaults()
{
	m_buttons.fill(InputBinding{});
	for (const auto &entry : kButtonTable)
		m_buttons[buttonIndex(entry.button)] = defaultButtonBinding(entry);

	m_thumbsticks.fill(ThumbstickInput{});
	for (const auto &entry : kThumbstickTable)
	{
		ThumbstickInput input;
		input.is_mouse_move = false;
		for (std::size_t i = 0; i < kDirectionCount; ++i)
		{
			const DirectionProfileEntry &direction = entry.directions[i];
			input.*kDirectionMembers[i] =
				defaultBindingFor(direction.defaultVk, direction.defaultDisplayName);
		}
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	m_triggers.fill(TriggerInput{});
	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.binding = defaultBindingFor(entry.defaultVk, entry.defaultDisplayName);
		input.threshold = kDefaultTriggerThreshold;
		m_triggers[triggerIndex(entry.trigger)] = input;
	}
}

void KeymapProfile::loadFromSettings(QSettings const &settings)
{
	qDebug() << "Loading mappings from profile:" << settings.fileName();

	for (const auto &entry : kButtonTable)
	{
		const InputBinding defaultValue = defaultButtonBinding(entry);
		m_buttons[buttonIndex(entry.button)] =
			loadBinding(settings,
						QString("buttons/") + entry.profileKey,
						QString("button_display_names/") + entry.profileKey,
						entry.defaultDisplayName,
						defaultValue);
	}

	for (const auto &entry : kThumbstickTable)
	{
		ThumbstickInput input;
		input.is_mouse_move = settings.value(QString(entry.modeKey), false).toBool();
		for (std::size_t i = 0; i < kDirectionCount; ++i)
			loadDirection(settings, entry.directions[i], input.*kDirectionMembers[i]);
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.binding = loadBinding(settings,
									QString(entry.key),
									QString(entry.displayNameKey),
									entry.defaultDisplayName,
									defaultBindingFor(entry.defaultVk, entry.defaultDisplayName));
		const float loadedThreshold =
			settings.value(QString(entry.thresholdKey), kDefaultTriggerThreshold).toFloat();
		input.threshold = validateThreshold(loadedThreshold, kDefaultTriggerThreshold);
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
		saveBinding(settings,
					QString("buttons/") + entry.profileKey,
					QString("button_display_names/") + entry.profileKey,
					m_buttons[buttonIndex(entry.button)]);
	}

	for (const auto &entry : kThumbstickTable)
	{
		const ThumbstickInput &input = m_thumbsticks[thumbstickIndex(entry.thumbstick)];
		settings.setValue(QString(entry.modeKey), input.is_mouse_move);
		for (std::size_t i = 0; i < kDirectionCount; ++i)
			saveDirection(settings, entry.directions[i], input.*kDirectionMembers[i]);
	}

	for (const auto &entry : kTriggerTable)
	{
		const TriggerInput &input = m_triggers[triggerIndex(entry.trigger)];
		saveBinding(settings, QString(entry.key), QString(entry.displayNameKey), input.binding);
		settings.setValue(QString(entry.thresholdKey), input.threshold);
	}
}
