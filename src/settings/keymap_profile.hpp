#pragma once

#include "input_types.hpp"

#include <QString>
#include <array>
#include <cstddef>

class QSettings;

class KeymapProfile
{
  public:
	KeymapProfile();
	~KeymapProfile() = default;
	KeymapProfile(const KeymapProfile &) = default;
	KeymapProfile &operator=(const KeymapProfile &) = default;

	bool load(const QString &profilePath);
	bool save(const QString &profilePath) const;

	const InputBinding &buttonBinding(GamepadButtons button) const;
	void setButtonBinding(GamepadButtons button, const InputBinding &binding);

	const ThumbstickInput &thumbstickInput(Thumbstick thumb) const;
	void setThumbstickInput(Thumbstick thumb, const ThumbstickInput &input);

	const TriggerInput &triggerInput(Trigger trigger) const;
	void setTriggerInput(Trigger trigger, const TriggerInput &input);

	void resetToDefaults();

  private:
	static constexpr std::size_t kButtonCount = 14;

	std::array<InputBinding, kButtonCount> m_buttons{};
	std::array<ThumbstickInput, 2> m_thumbsticks{};
	std::array<TriggerInput, 2> m_triggers{};

	void loadFromSettings(QSettings const &settings);
	void saveToSettings(QSettings &settings) const;
};
