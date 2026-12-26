#include "keymap_profile.hpp"

#include <QDebug>
#include <QFile>
#include <QSettings>
#include <algorithm>
#include <bit>
#include <cmath>
#include <exception>
#include <iterator>

namespace
{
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
	quint16 defaultUsage;
	MouseButton defaultMouseButton;
};

constexpr ButtonProfileEntry kButtonTable[] = {
	{GamepadButtons_A, "A", "Enter", hid::Enter, MouseButton::None},
	{GamepadButtons_B, "B", "Escape", hid::Escape, MouseButton::None},
	{GamepadButtons_X, "X", "Shift", hid::LeftShift, MouseButton::None},
	{GamepadButtons_Y, "Y", "Ctrl", hid::LeftCtrl, MouseButton::None},
	{GamepadButtons_RightShoulder, "RS", "Right Click", 0, MouseButton::Right},
	{GamepadButtons_LeftShoulder, "LS", "Left Click", 0, MouseButton::Left},
	{GamepadButtons_DPadDown, "DPADDOWN", "Down", hid::Down, MouseButton::None},
	{GamepadButtons_DPadUp, "DPADUP", "Up", hid::Up, MouseButton::None},
	{GamepadButtons_DPadRight, "DPADRIGHT", "Right", hid::Right, MouseButton::None},
	{GamepadButtons_DPadLeft, "DPADLEFT", "Left", hid::Left, MouseButton::None},
	{GamepadButtons_View, "VIEW", "Tab", hid::Tab, MouseButton::None},
	{GamepadButtons_Menu, "MENU", "Menu", hid::Application, MouseButton::None},
	{GamepadButtons_LeftThumbstick, "LTHUMB", "Shift", hid::LeftShift, MouseButton::None},
	{GamepadButtons_RightThumbstick, "RTHUMB", "Ctrl", hid::LeftCtrl, MouseButton::None}};
static_assert(std::size(kButtonTable) == KeymapProfile::kButtonCount);

struct DirectionProfileEntry
{
	const char *key;
	const char *displayNameKey;
	const char *defaultDisplayName;
	quint16 defaultUsage;
};

constexpr std::size_t kDirectionCount = 4;

struct ThumbstickProfileEntry
{
	Thumbstick thumbstick;
	const char *modeKey;
	std::array<DirectionProfileEntry, kDirectionCount> directions;
};

constexpr ThumbstickProfileEntry kThumbstickTable[] = {
	{Thumbstick::Left,
	 "thumbsticks/LeftThumbstickMode",
	 {DirectionProfileEntry{"thumbsticks/LeftThumbstickUp",
							"thumbstick_display_names/LeftThumbstickUp",
							"W",
							hid::W},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickDown",
							"thumbstick_display_names/LeftThumbstickDown",
							"S",
							hid::S},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickLeft",
							"thumbstick_display_names/LeftThumbstickLeft",
							"A",
							hid::A},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickRight",
							"thumbstick_display_names/LeftThumbstickRight",
							"D",
							hid::D}}},
	{Thumbstick::Right,
	 "thumbsticks/RightThumbstickMode",
	 {DirectionProfileEntry{"thumbsticks/RightThumbstickUp",
							"thumbstick_display_names/RightThumbstickUp",
							"Up",
							hid::Up},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickDown",
							"thumbstick_display_names/RightThumbstickDown",
							"Down",
							hid::Down},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickLeft",
							"thumbstick_display_names/RightThumbstickLeft",
							"Left",
							hid::Left},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickRight",
							"thumbstick_display_names/RightThumbstickRight",
							"Right",
							hid::Right}}}};
static_assert(std::size(kThumbstickTable) == KeymapProfile::kThumbstickCount);

struct TriggerProfileEntry
{
	Trigger trigger;
	const char *key;
	const char *thresholdKey;
	const char *displayNameKey;
	const char *defaultDisplayName;
	quint16 defaultUsage;
};

constexpr float kDefaultTriggerThreshold = 0.5f;

constexpr TriggerProfileEntry kTriggerTable[] = {{Trigger::Left,
												  "triggers/LeftTriggerKey",
												  "triggers/LeftTriggerThreshold",
												  "trigger_display_names/LeftTrigger",
												  "Left Shift",
												  hid::LeftShift},
												 {Trigger::Right,
												  "triggers/RightTriggerKey",
												  "triggers/RightTriggerThreshold",
												  "trigger_display_names/RightTrigger",
												  "Left Ctrl",
												  hid::LeftCtrl}};
static_assert(std::size(kTriggerTable) == KeymapProfile::kTriggerCount);

InputBinding defaultBindingFor(quint16 usage, const char *displayName)
{
	return keyBinding(usage, displayName);
}

InputBinding defaultButtonBinding(const ButtonProfileEntry &entry)
{
	if (entry.defaultMouseButton != MouseButton::None)
		return mouseBinding(entry.defaultMouseButton, entry.defaultDisplayName);
	return defaultBindingFor(entry.defaultUsage, entry.defaultDisplayName);
}

InputBinding loadBinding(const QSettings &settings,
						 int schemaVersion,
						 const QString &valueKey,
						 const QString &displayNameKey,
						 const char *defaultDisplayName,
						 const InputBinding &defaultValue)
{
	InputBinding binding;
	if (!settings.contains(valueKey))
	{
		binding = defaultValue;
	}
	else if (schemaVersion >= kProfileSchemaVersion)
	{
		const QString stored = settings.value(valueKey).toString();
		binding = decodeBinding(stored);
		if (!stored.trimmed().isEmpty() && !binding.isBound())
		{
			qWarning() << "Invalid binding token in profile entry" << valueKey << ":" << stored
					   << "- using default";
			binding = defaultValue;
		}
	}
	else
	{
		bool ok = false;
		const quint32 stored = settings.value(valueKey).toUInt(&ok);
		if (!ok)
		{
			qWarning() << "Invalid legacy binding in profile entry" << valueKey << "- using default";
			binding = defaultValue;
		}
		else
		{
			binding = decodeLegacyBinding(stored);
			if (stored != 0 && !binding.isBound())
			{
				qWarning() << "Unmapped legacy binding in profile entry" << valueKey << ":" << stored
						   << "- using default";
				binding = defaultValue;
			}
		}
	}
	if (!binding.isBound())
		return {};
	const QString loadedName = settings.value(displayNameKey, defaultDisplayName).toString();
	binding.displayName = loadedName.isEmpty() ? QString::fromUtf8(defaultDisplayName) : loadedName;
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

void loadDirection(const QSettings &settings,
				   int schemaVersion,
				   const DirectionProfileEntry &entry,
				   InputBinding &out)
{
	const InputBinding defaultValue = defaultBindingFor(entry.defaultUsage, entry.defaultDisplayName);
	out = loadBinding(settings,
					  schemaVersion,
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
				defaultBindingFor(direction.defaultUsage, direction.defaultDisplayName);
		}
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	m_triggers.fill(TriggerInput{});
	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.binding = defaultBindingFor(entry.defaultUsage, entry.defaultDisplayName);
		input.threshold = kDefaultTriggerThreshold;
		m_triggers[triggerIndex(entry.trigger)] = input;
	}
}

void KeymapProfile::loadFromSettings(QSettings const &settings)
{
	qDebug() << "Loading mappings from profile:" << settings.fileName();
	const int schemaVersion = settings.value(kProfileSchemaVersionKey, 1).toInt();

	for (const auto &entry : kButtonTable)
	{
		const InputBinding defaultValue = defaultButtonBinding(entry);
		m_buttons[buttonIndex(entry.button)] =
			loadBinding(settings,
						schemaVersion,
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
			loadDirection(settings, schemaVersion, entry.directions[i], input.*kDirectionMembers[i]);
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.binding = loadBinding(settings,
									schemaVersion,
									QString(entry.key),
									QString(entry.displayNameKey),
									entry.defaultDisplayName,
									defaultBindingFor(entry.defaultUsage, entry.defaultDisplayName));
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
	settings.setValue(kProfileSchemaVersionKey, kProfileSchemaVersion);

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
