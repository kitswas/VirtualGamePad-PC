#pragma once

#include "../../VGP_Data_Exchange/C/GameButtons.h"

#include <array>
#include <cstddef>
#include <iterator>

/**
 * Thumbstick enum
 */
enum class Thumbstick
{
	Left,
	Right
};

/**
 * Canonical thumbstick order.
 */
inline constexpr auto kThumbstickOrder = std::to_array<Thumbstick>({Thumbstick::Left, Thumbstick::Right});
inline constexpr std::size_t kThumbstickCount = kThumbstickOrder.size();

/**
 * Trigger enum
 */
enum class Trigger
{
	Left,
	Right
};

/**
 * Canonical trigger order.
 */
inline constexpr auto kTriggerOrder = std::to_array<Trigger>({Trigger::Left, Trigger::Right});
inline constexpr std::size_t kTriggerCount = kTriggerOrder.size();

/**
 * Canonical metadata for a gamepad button.
 *
 * Entries are ordered by bitIndex, matching the wire flag order. profileKey is
 * the INI token used by keymap profiles and debugName is the name used in logs.
 */
struct GamepadButtonInfo
{
	GamepadButtons button;
	const char *profileKey;
	const char *debugName;
	std::size_t bitIndex;
};

inline constexpr auto kGamepadButtons =
	std::to_array<GamepadButtonInfo>({{GamepadButtons_Menu, "MENU", "Menu", 0},
									  {GamepadButtons_View, "VIEW", "View", 1},
									  {GamepadButtons_A, "A", "A", 2},
									  {GamepadButtons_B, "B", "B", 3},
									  {GamepadButtons_X, "X", "X", 4},
									  {GamepadButtons_Y, "Y", "Y", 5},
									  {GamepadButtons_DPadUp, "DPADUP", "DPadUp", 6},
									  {GamepadButtons_DPadDown, "DPADDOWN", "DPadDown", 7},
									  {GamepadButtons_DPadLeft, "DPADLEFT", "DPadLeft", 8},
									  {GamepadButtons_DPadRight, "DPADRIGHT", "DPadRight", 9},
									  {GamepadButtons_LeftShoulder, "LS", "LeftShoulder", 10},
									  {GamepadButtons_RightShoulder, "RS", "RightShoulder", 11},
									  {GamepadButtons_LeftThumbstick, "LTHUMB", "LeftThumbstick", 12},
									  {GamepadButtons_RightThumbstick, "RTHUMB", "RightThumbstick", 13}});

inline constexpr std::size_t kGamepadButtonCount = kGamepadButtons.size();

constexpr bool gamepadButtonTableIsConsistent()
{
	for (std::size_t i = 0; i < kGamepadButtonCount; ++i)
	{
		const GamepadButtonInfo &info = kGamepadButtons[i];
		if (info.bitIndex != i)
			return false;
		if (static_cast<unsigned>(info.button) != (1u << info.bitIndex))
			return false;
	}
	return true;
}
static_assert(gamepadButtonTableIsConsistent());
