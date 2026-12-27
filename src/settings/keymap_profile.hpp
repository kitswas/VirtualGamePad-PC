#pragma once

#include "gamepad_types.hpp"
#include "input_types.hpp"

#include <QString>
#include <array>
#include <cstddef>
#include <iterator>

class QSettings;

class KeymapProfile
{
  public:
	static constexpr std::size_t kButtonCount = std::size(kGamepadButtons);
	static constexpr std::size_t kThumbstickCount = std::size(kThumbstickOrder);
	static constexpr std::size_t kTriggerCount = std::size(kTriggerOrder);

	KeymapProfile();
	~KeymapProfile() = default;
	KeymapProfile(const KeymapProfile &other);
	KeymapProfile &operator=(const KeymapProfile &other);
	KeymapProfile(KeymapProfile &&) noexcept = default;
	KeymapProfile &operator=(KeymapProfile &&) noexcept = default;

	bool load(const QString &profilePath);
	bool save(const QString &profilePath) const;

	InputBinding buttonBinding(GamepadButtons button) const;
	void setButtonBinding(GamepadButtons button, const InputBinding &binding);

	const ThumbstickInput &thumbstickInput(Thumbstick thumb) const;
	void setThumbstickInput(Thumbstick thumb, const ThumbstickInput &input);

	const TriggerInput &triggerInput(Trigger trigger) const;
	void setTriggerInput(Trigger trigger, const TriggerInput &input);

	void resetToDefaults();

  private:
	std::array<InputBinding, kButtonCount> m_buttons{};
	std::array<ThumbstickInput, kThumbstickCount> m_thumbsticks{};
	std::array<TriggerInput, kTriggerCount> m_triggers{};
	QString m_originalPath;
	bool m_preserveOriginal = false;

	void loadFromSettings(QSettings const &settings);
	void saveToSettings(QSettings &settings) const;
};
