#pragma once

#include "../../VGP_Data_Exchange/C/GameButtons.h"

#include <cstddef>
#include <iterator>

/**
 * Thumbstick enum
 */
enum Thumbstick
{
	Left,
	Right
};

/**
 * Canonical thumbstick order.
 */
inline constexpr Thumbstick kThumbstickOrder[] = {Thumbstick::Left, Thumbstick::Right};
inline constexpr std::size_t kThumbstickCount = std::size(kThumbstickOrder);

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
inline constexpr Trigger kTriggerOrder[] = {Trigger::Left, Trigger::Right};
inline constexpr std::size_t kTriggerCount = std::size(kTriggerOrder);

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

inline constexpr GamepadButtonInfo kGamepadButtons[] = {
	{GamepadButtons_Menu, "MENU", "Menu", 0},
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
	{GamepadButtons_RightThumbstick, "RTHUMB", "RightThumbstick", 13}};

inline constexpr std::size_t kGamepadButtonCount = std::size(kGamepadButtons);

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
