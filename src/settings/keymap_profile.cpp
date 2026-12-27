#include "keymap_profile.hpp"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStringConverter>
#include <algorithm>
#include <cmath>
#include <exception>
#include <iterator>
#include <optional>

namespace
{
// Profiles without schema_version were written by builds that stored raw platform codes (v1).
constexpr int kLegacyDefaultSchemaVersion = 1;

std::optional<std::size_t> buttonIndex(GamepadButtons button)
{
	for (const auto &info : kGamepadButtons)
		if (info.button == button)
			return info.bitIndex;
	return std::nullopt;
}

constexpr std::size_t thumbstickIndex(Thumbstick thumbstick)
{
	for (std::size_t i = 0; i < std::size(kThumbstickOrder); ++i)
		if (kThumbstickOrder[i] == thumbstick)
			return i;
	return KeymapProfile::kThumbstickCount;
}

constexpr std::size_t triggerIndex(Trigger trigger)
{
	for (std::size_t i = 0; i < std::size(kTriggerOrder); ++i)
		if (kTriggerOrder[i] == trigger)
			return i;
	return KeymapProfile::kTriggerCount;
}

struct ButtonProfileDefaults
{
	GamepadButtons button;
	quint16 defaultUsage;
	MouseButton defaultMouseButton;
};

// Indexed by GamepadButtonInfo::bitIndex; the static_assert below proves the order
// matches kGamepadButtons, and INI keys come from kGamepadButtons.
constexpr ButtonProfileDefaults kButtonTable[] = {
	{GamepadButtons_Menu, hid::Application, MouseButton::None},
	{GamepadButtons_View, hid::Tab, MouseButton::None},
	{GamepadButtons_A, hid::Enter, MouseButton::None},
	{GamepadButtons_B, hid::Escape, MouseButton::None},
	{GamepadButtons_X, hid::LeftShift, MouseButton::None},
	{GamepadButtons_Y, hid::LeftCtrl, MouseButton::None},
	{GamepadButtons_DPadUp, hid::Up, MouseButton::None},
	{GamepadButtons_DPadDown, hid::Down, MouseButton::None},
	{GamepadButtons_DPadLeft, hid::Left, MouseButton::None},
	{GamepadButtons_DPadRight, hid::Right, MouseButton::None},
	{GamepadButtons_LeftShoulder, 0, MouseButton::Left},
	{GamepadButtons_RightShoulder, 0, MouseButton::Right},
	{GamepadButtons_LeftThumbstick, hid::LeftShift, MouseButton::None},
	{GamepadButtons_RightThumbstick, hid::LeftCtrl, MouseButton::None}};
static_assert(std::size(kButtonTable) == KeymapProfile::kButtonCount,
			  "kButtonTable must have one entry per gamepad button");

constexpr bool buttonTableIsConsistent()
{
	for (std::size_t i = 0; i < std::size(kButtonTable); ++i)
	{
		if (kButtonTable[i].button != kGamepadButtons[i].button)
			return false;
		if (kGamepadButtons[i].bitIndex != i)
			return false;
	}
	return true;
}
static_assert(buttonTableIsConsistent(), "kButtonTable order must match kGamepadButtons canonical order");

struct DirectionProfileEntry
{
	const char *key;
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
	 {DirectionProfileEntry{"thumbsticks/LeftThumbstickUp", hid::W},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickDown", hid::S},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickLeft", hid::A},
	  DirectionProfileEntry{"thumbsticks/LeftThumbstickRight", hid::D}}},
	{Thumbstick::Right,
	 "thumbsticks/RightThumbstickMode",
	 {DirectionProfileEntry{"thumbsticks/RightThumbstickUp", hid::Up},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickDown", hid::Down},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickLeft", hid::Left},
	  DirectionProfileEntry{"thumbsticks/RightThumbstickRight", hid::Right}}}};
static_assert(std::size(kThumbstickTable) == KeymapProfile::kThumbstickCount);

struct TriggerProfileEntry
{
	Trigger trigger;
	const char *key;
	const char *thresholdKey;
	quint16 defaultUsage;
};

constexpr float kDefaultTriggerThreshold = 0.5f;

constexpr TriggerProfileEntry kTriggerTable[] = {
	{Trigger::Left, "triggers/LeftTriggerKey", "triggers/LeftTriggerThreshold", hid::LeftShift},
	{Trigger::Right, "triggers/RightTriggerKey", "triggers/RightTriggerThreshold", hid::LeftCtrl}};
static_assert(std::size(kTriggerTable) == KeymapProfile::kTriggerCount,
			  "kTriggerTable must have one entry per trigger");

constexpr bool triggerTableIsConsistent()
{
	for (std::size_t i = 0; i < std::size(kTriggerTable); ++i)
		if (kTriggerTable[i].trigger != kTriggerOrder[i])
			return false;
	return true;
}
static_assert(triggerTableIsConsistent(), "kTriggerTable order must match kTriggerOrder canonical order");

InputBinding defaultButtonBinding(const ButtonProfileDefaults &entry)
{
	if (entry.defaultMouseButton != MouseButton::None)
		return mouseBinding(entry.defaultMouseButton);
	return keyBinding(entry.defaultUsage);
}

InputBinding loadBinding(const QSettings &settings,
						 int schemaVersion,
						 const QString &valueKey,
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
	return binding.isBound() ? binding : InputBinding{};
}

void saveBinding(QSettings &settings, const QString &valueKey, const InputBinding &binding)
{
	settings.setValue(valueKey, encodeBinding(binding));
}

void loadDirection(const QSettings &settings,
				   int schemaVersion,
				   const DirectionProfileEntry &entry,
				   InputBinding &out)
{
	const InputBinding defaultValue = keyBinding(entry.defaultUsage);
	out = loadBinding(settings, schemaVersion, QString(entry.key), defaultValue);
}

void saveDirection(QSettings &settings, const DirectionProfileEntry &entry, const InputBinding &input)
{
	saveBinding(settings, QString(entry.key), input);
}

constexpr std::array<InputBinding ThumbstickInput::*, kDirectionCount> kDirectionMembers =
	{&ThumbstickInput::up, &ThumbstickInput::down, &ThumbstickInput::left, &ThumbstickInput::right};

float validateThreshold(float value, float fallback)
{
	if (!std::isfinite(value))
		return fallback;
	return std::clamp(value, 0.0f, 1.0f);
}

bool isReadableIniText(QString text)
{
	if (text.startsWith(QChar::ByteOrderMark))
		text.remove(0, 1);
	const QStringList lines = text.split('\n');
	for (QString line : lines)
	{
		if (line.endsWith('\r'))
			line.chop(1);
		const QString trimmed = line.trimmed();
		if (trimmed.isEmpty() || trimmed.startsWith(';') || trimmed.startsWith('#'))
			continue;
		for (const QChar ch : trimmed)
		{
			if (ch.unicode() < 0x20 && ch != '\t')
				return false;
		}
		if (trimmed.startsWith('['))
		{
			if (!trimmed.endsWith(']') || trimmed.size() <= 2)
				return false;
			continue;
		}
		if (trimmed.indexOf('=') <= 0)
			return false;
	}
	return true;
}

bool isValidProfileFile(const QString &profilePath)
{
	QFile file(profilePath);
	if (!file.open(QIODevice::ReadOnly))
		return false;
	QStringDecoder decoder(QStringDecoder::Utf8);
	const QString text = decoder.decode(file.readAll());
	return !decoder.hasError() && isReadableIniText(text);
}

} // namespace

KeymapProfile::KeymapProfile()
{
	resetToDefaults();
}

KeymapProfile::KeymapProfile(const KeymapProfile &other)
	: m_buttons(other.m_buttons), m_thumbsticks(other.m_thumbsticks), m_triggers(other.m_triggers)
{
}

KeymapProfile &KeymapProfile::operator=(const KeymapProfile &other)
{
	if (this != &other)
	{
		m_buttons = other.m_buttons;
		m_thumbsticks = other.m_thumbsticks;
		m_triggers = other.m_triggers;
		m_originalPath.clear();
		m_preserveOriginal = false;
	}
	return *this;
}

bool KeymapProfile::load(const QString &profilePath)
{
	m_originalPath.clear();
	m_preserveOriginal = false;
	if (!QFile::exists(profilePath))
	{
		qInfo() << "Profile file" << profilePath << "does not exist. Loading defaults.";
		resetToDefaults();
		return false;
	}

	auto preserveOriginal = [this, &profilePath]()
	{
		resetToDefaults();
		m_originalPath = profilePath;
		m_preserveOriginal = true;
	};

	try
	{
		if (!isValidProfileFile(profilePath))
		{
			qWarning() << "Failed to parse keymap profile:" << profilePath;
			preserveOriginal();
			return false;
		}
		QSettings settings(profilePath, QSettings::IniFormat);
		if (settings.status() != QSettings::NoError)
		{
			qWarning() << "Failed to open keymap profile:" << profilePath;
			preserveOriginal();
			return false;
		}
		loadFromSettings(settings);
		return true;
	}
	catch (const std::exception &e)
	{
		qWarning() << "Error loading keymap profile" << profilePath << ":" << e.what()
				   << "Loading defaults.";
		preserveOriginal();
		return false;
	}
	catch (...)
	{
		qWarning() << "Error loading keymap profile" << profilePath << ". Loading defaults.";
		preserveOriginal();
		return false;
	}
}

bool KeymapProfile::save(const QString &profilePath) const
{
	if (m_preserveOriginal)
	{
		if (QFileInfo(m_originalPath).absoluteFilePath() == QFileInfo(profilePath).absoluteFilePath())
			return true;
		if (!QFile::exists(m_originalPath) || !QFile::copy(m_originalPath, profilePath))
		{
			qWarning() << "Failed to preserve original profile:" << m_originalPath;
			return false;
		}
		return true;
	}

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

InputBinding KeymapProfile::buttonBinding(GamepadButtons button) const
{
	const std::optional<std::size_t> index = buttonIndex(button);
	if (!index)
		return InputBinding{};
	return m_buttons[*index];
}

void KeymapProfile::setButtonBinding(GamepadButtons button, const InputBinding &binding)
{
	const std::optional<std::size_t> index = buttonIndex(button);
	if (!index)
		return;

	m_preserveOriginal = false;
	if (!binding.isBound())
	{
		m_buttons[*index] = {};
		return;
	}
	m_buttons[*index] = binding;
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
	if (index >= KeymapProfile::kThumbstickCount)
		return;
	m_preserveOriginal = false;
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
	m_preserveOriginal = false;
	TriggerInput stored = input;
	stored.threshold = validateThreshold(stored.threshold, kDefaultTriggerThreshold);
	m_triggers[index] = stored;
}

void KeymapProfile::resetToDefaults()
{
	m_originalPath.clear();
	m_preserveOriginal = false;
	m_buttons.fill(InputBinding{});
	for (const auto &info : kGamepadButtons)
		m_buttons[info.bitIndex] = defaultButtonBinding(kButtonTable[info.bitIndex]);

	m_thumbsticks.fill(ThumbstickInput{});
	for (const auto &entry : kThumbstickTable)
	{
		ThumbstickInput input;
		input.is_mouse_move = false;
		for (std::size_t i = 0; i < kDirectionCount; ++i)
		{
			const DirectionProfileEntry &direction = entry.directions[i];
			input.*kDirectionMembers[i] = keyBinding(direction.defaultUsage);
		}
		m_thumbsticks[thumbstickIndex(entry.thumbstick)] = input;
	}

	m_triggers.fill(TriggerInput{});
	for (const auto &entry : kTriggerTable)
	{
		TriggerInput input;
		input.binding = keyBinding(entry.defaultUsage);
		input.threshold = kDefaultTriggerThreshold;
		m_triggers[triggerIndex(entry.trigger)] = input;
	}
}

void KeymapProfile::loadFromSettings(QSettings const &settings)
{
	qDebug() << "Loading mappings from profile:" << settings.fileName();
	const int schemaVersion = settings.value(kProfileSchemaVersionKey, kLegacyDefaultSchemaVersion).toInt();

	for (const auto &info : kGamepadButtons)
	{
		m_buttons[info.bitIndex] = loadBinding(settings,
											   schemaVersion,
											   QString("buttons/") + info.profileKey,
											   defaultButtonBinding(kButtonTable[info.bitIndex]));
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
		input.binding =
			loadBinding(settings, schemaVersion, QString(entry.key), keyBinding(entry.defaultUsage));
		const float loadedThreshold =
			settings.value(QString(entry.thresholdKey), kDefaultTriggerThreshold).toFloat();
		input.threshold = validateThreshold(loadedThreshold, kDefaultTriggerThreshold);
		m_triggers[triggerIndex(entry.trigger)] = input;
	}
}

void KeymapProfile::saveToSettings(QSettings &settings) const
{
	qDebug() << "Saving mappings to profile:" << settings.fileName();

	// Remove old sections so legacy/unsupported keys from earlier profiles are
	// dropped instead of lingering alongside the freshly written entries.
	settings.remove("buttons");
	settings.remove("button_display_names");
	settings.remove("thumbsticks");
	settings.remove("thumbstick_display_names");
	settings.remove("triggers");
	settings.remove("trigger_display_names");
	settings.setValue(kProfileSchemaVersionKey, kProfileSchemaVersion);

	for (const auto &info : kGamepadButtons)
		saveBinding(settings, QString("buttons/") + info.profileKey, m_buttons[info.bitIndex]);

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
		saveBinding(settings, QString(entry.key), input.binding);
		settings.setValue(QString(entry.thresholdKey), input.threshold);
	}
}
