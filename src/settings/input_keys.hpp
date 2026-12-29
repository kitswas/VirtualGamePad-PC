#pragma once

#include <QtGlobal>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace input_keys
{
enum class WinScanPrefix : uint8_t
{
	None,
	Extended,
	ExtendedOptional // MapVirtualKeyW may omit the 0xE0 prefix
};

// X11 native scan codes are evdev KEY_* codes shifted up by 8.
inline constexpr quint16 kX11ScanCodeOffset = 8;

struct HidKeyRow
{
	quint16 usage;				 // USB HID Keyboard/Keypad page (0x07) usage ID
	quint16 winScan;			 // PC scan code set 1 code without the extended prefix
	WinScanPrefix winScanPrefix; // Extended prefix required by the scan code
	quint16 linuxKey;			 // Linux evdev KEY_* code
	const char *fallbackLabel;	 // Built-in label when the OS layout lookup is unavailable
	bool isCharacter;			 // Character key whose label depends on the active layout
};

// clang-format off
inline constexpr auto kHidKeys = std::to_array<HidKeyRow>({
	{0x04, 0x1E, WinScanPrefix::None, 30, "A", true}, // A
	{0x05, 0x30, WinScanPrefix::None, 48, "B", true}, // B
	{0x06, 0x2E, WinScanPrefix::None, 46, "C", true}, // C
	{0x07, 0x20, WinScanPrefix::None, 32, "D", true}, // D
	{0x08, 0x12, WinScanPrefix::None, 18, "E", true}, // E
	{0x09, 0x21, WinScanPrefix::None, 33, "F", true}, // F
	{0x0A, 0x22, WinScanPrefix::None, 34, "G", true}, // G
	{0x0B, 0x23, WinScanPrefix::None, 35, "H", true}, // H
	{0x0C, 0x17, WinScanPrefix::None, 23, "I", true}, // I
	{0x0D, 0x24, WinScanPrefix::None, 36, "J", true}, // J
	{0x0E, 0x25, WinScanPrefix::None, 37, "K", true}, // K
	{0x0F, 0x26, WinScanPrefix::None, 38, "L", true}, // L
	{0x10, 0x32, WinScanPrefix::None, 50, "M", true}, // M
	{0x11, 0x31, WinScanPrefix::None, 49, "N", true}, // N
	{0x12, 0x18, WinScanPrefix::None, 24, "O", true}, // O
	{0x13, 0x19, WinScanPrefix::None, 25, "P", true}, // P
	{0x14, 0x10, WinScanPrefix::None, 16, "Q", true}, // Q
	{0x15, 0x13, WinScanPrefix::None, 19, "R", true}, // R
	{0x16, 0x1F, WinScanPrefix::None, 31, "S", true}, // S
	{0x17, 0x14, WinScanPrefix::None, 20, "T", true}, // T
	{0x18, 0x16, WinScanPrefix::None, 22, "U", true}, // U
	{0x19, 0x2F, WinScanPrefix::None, 47, "V", true}, // V
	{0x1A, 0x11, WinScanPrefix::None, 17, "W", true}, // W
	{0x1B, 0x2D, WinScanPrefix::None, 45, "X", true}, // X
	{0x1C, 0x15, WinScanPrefix::None, 21, "Y", true}, // Y
	{0x1D, 0x2C, WinScanPrefix::None, 44, "Z", true}, // Z
	{0x1E, 0x02, WinScanPrefix::None, 2, "1", true}, // 1
	{0x1F, 0x03, WinScanPrefix::None, 3, "2", true}, // 2
	{0x20, 0x04, WinScanPrefix::None, 4, "3", true}, // 3
	{0x21, 0x05, WinScanPrefix::None, 5, "4", true}, // 4
	{0x22, 0x06, WinScanPrefix::None, 6, "5", true}, // 5
	{0x23, 0x07, WinScanPrefix::None, 7, "6", true}, // 6
	{0x24, 0x08, WinScanPrefix::None, 8, "7", true}, // 7
	{0x25, 0x09, WinScanPrefix::None, 9, "8", true}, // 8
	{0x26, 0x0A, WinScanPrefix::None, 10, "9", true}, // 9
	{0x27, 0x0B, WinScanPrefix::None, 11, "0", true}, // 0
	{0x28, 0x1C, WinScanPrefix::None, 28, "Enter", false}, // Enter
	{0x29, 0x01, WinScanPrefix::None, 1, "Escape", false}, // Escape
	{0x2A, 0x0E, WinScanPrefix::None, 14, "Backspace", false}, // Backspace
	{0x2B, 0x0F, WinScanPrefix::None, 15, "Tab", false}, // Tab
	{0x2C, 0x39, WinScanPrefix::None, 57, "Space", false}, // Space
	{0x2D, 0x0C, WinScanPrefix::None, 12, "-", true}, // Minus
	{0x2E, 0x0D, WinScanPrefix::None, 13, "=", true}, // Equal
	{0x2F, 0x1A, WinScanPrefix::None, 26, "[", true}, // LeftBracket
	{0x30, 0x1B, WinScanPrefix::None, 27, "]", true}, // RightBracket
	{0x31, 0x2B, WinScanPrefix::None, 43, "\\", true}, // Backslash
	{0x33, 0x27, WinScanPrefix::None, 39, ";", true}, // Semicolon
	{0x34, 0x28, WinScanPrefix::None, 40, "'", true}, // Quote
	{0x35, 0x29, WinScanPrefix::None, 41, "`", true}, // Grave
	{0x36, 0x33, WinScanPrefix::None, 51, ",", true}, // Comma
	{0x37, 0x34, WinScanPrefix::None, 52, ".", true}, // Period
	{0x38, 0x35, WinScanPrefix::None, 53, "/", true}, // Slash
	{0x39, 0x3A, WinScanPrefix::None, 58, "Caps Lock", false}, // CapsLock
	{0x3A, 0x3B, WinScanPrefix::None, 59, "F1", false}, // F1
	{0x3B, 0x3C, WinScanPrefix::None, 60, "F2", false}, // F2
	{0x3C, 0x3D, WinScanPrefix::None, 61, "F3", false}, // F3
	{0x3D, 0x3E, WinScanPrefix::None, 62, "F4", false}, // F4
	{0x3E, 0x3F, WinScanPrefix::None, 63, "F5", false}, // F5
	{0x3F, 0x40, WinScanPrefix::None, 64, "F6", false}, // F6
	{0x40, 0x41, WinScanPrefix::None, 65, "F7", false}, // F7
	{0x41, 0x42, WinScanPrefix::None, 66, "F8", false}, // F8
	{0x42, 0x43, WinScanPrefix::None, 67, "F9", false}, // F9
	{0x43, 0x44, WinScanPrefix::None, 68, "F10", false}, // F10
	{0x44, 0x57, WinScanPrefix::None, 87, "F11", false}, // F11
	{0x45, 0x58, WinScanPrefix::None, 88, "F12", false}, // F12
	{0x46, 0x37, WinScanPrefix::Extended, 99, "Print Screen", false}, // PrintScreen
	{0x47, 0x46, WinScanPrefix::None, 70, "Scroll Lock", false}, // ScrollLock
	{0x49, 0x52, WinScanPrefix::Extended, 110, "Insert", false}, // Insert
	{0x4A, 0x47, WinScanPrefix::Extended, 102, "Home", false}, // Home
	{0x4B, 0x49, WinScanPrefix::Extended, 104, "Page Up", false}, // PageUp
	{0x4C, 0x53, WinScanPrefix::Extended, 111, "Delete", false}, // Delete
	{0x4D, 0x4F, WinScanPrefix::Extended, 107, "End", false}, // End
	{0x4E, 0x51, WinScanPrefix::Extended, 109, "Page Down", false}, // PageDown
	{0x4F, 0x4D, WinScanPrefix::Extended, 106, "Right", false}, // Right
	{0x50, 0x4B, WinScanPrefix::Extended, 105, "Left", false}, // Left
	{0x51, 0x50, WinScanPrefix::Extended, 108, "Down", false}, // Down
	{0x52, 0x48, WinScanPrefix::Extended, 103, "Up", false}, // Up
	{0x53, 0x45, WinScanPrefix::ExtendedOptional, 69, "Num Lock", false}, // NumLock
	{0x54, 0x35, WinScanPrefix::Extended, 98, "Keypad /", false}, // KeypadSlash
	{0x55, 0x37, WinScanPrefix::None, 55, "Keypad *", false}, // KeypadAsterisk
	{0x56, 0x4A, WinScanPrefix::None, 74, "Keypad -", false}, // KeypadMinus
	{0x57, 0x4E, WinScanPrefix::None, 78, "Keypad +", false}, // KeypadPlus
	{0x58, 0x1C, WinScanPrefix::Extended, 96, "Keypad Enter", false}, // KeypadEnter
	{0x59, 0x4F, WinScanPrefix::None, 79, "Keypad 1", false}, // Keypad1
	{0x5A, 0x50, WinScanPrefix::None, 80, "Keypad 2", false}, // Keypad2
	{0x5B, 0x51, WinScanPrefix::None, 81, "Keypad 3", false}, // Keypad3
	{0x5C, 0x4B, WinScanPrefix::None, 75, "Keypad 4", false}, // Keypad4
	{0x5D, 0x4C, WinScanPrefix::None, 76, "Keypad 5", false}, // Keypad5
	{0x5E, 0x4D, WinScanPrefix::None, 77, "Keypad 6", false}, // Keypad6
	{0x5F, 0x47, WinScanPrefix::None, 71, "Keypad 7", false}, // Keypad7
	{0x60, 0x48, WinScanPrefix::None, 72, "Keypad 8", false}, // Keypad8
	{0x61, 0x49, WinScanPrefix::None, 73, "Keypad 9", false}, // Keypad9
	{0x62, 0x52, WinScanPrefix::None, 82, "Keypad 0", false}, // Keypad0
	{0x63, 0x53, WinScanPrefix::None, 83, "Keypad .", false}, // KeypadPeriod
	{0x64, 0x56, WinScanPrefix::None, 86, "\\", true}, // NonUSBackslash
	{0x65, 0x5D, WinScanPrefix::Extended, 127, "Menu", false}, // Application
	{0xE0, 0x1D, WinScanPrefix::None, 29, "Left Ctrl", false}, // LeftCtrl
	{0xE1, 0x2A, WinScanPrefix::None, 42, "Left Shift", false}, // LeftShift
	{0xE2, 0x38, WinScanPrefix::None, 56, "Left Alt", false}, // LeftAlt
	{0xE3, 0x5B, WinScanPrefix::Extended, 125, "Left Win", false}, // LeftGUI
	{0xE4, 0x1D, WinScanPrefix::Extended, 97, "Right Ctrl", false}, // RightCtrl
	{0xE5, 0x36, WinScanPrefix::None, 54, "Right Shift", false}, // RightShift
	{0xE6, 0x38, WinScanPrefix::Extended, 100, "Right Alt", false}, // RightAlt
	{0xE7, 0x5C, WinScanPrefix::Extended, 126, "Right Win", false}, // RightGUI
});
// clang-format on

constexpr quint16 windowsScanCode(const HidKeyRow &row)
{
	constexpr quint16 kExtendedScanFlag = 0xE000;
	const quint16 prefix = row.winScanPrefix == WinScanPrefix::None ? 0 : kExtendedScanFlag;
	return static_cast<quint16>(prefix | row.winScan);
}

constexpr const HidKeyRow *rowForUsage(quint16 usage)
{
	for (const auto &row : kHidKeys)
	{
		if (row.usage == usage)
			return &row;
	}
	return nullptr;
}

constexpr const HidKeyRow *rowForWindowsScan(quint16 scan)
{
	const auto prefix = static_cast<quint16>(scan >> 8);
	if (prefix != 0x00 && prefix != 0xE0)
		return nullptr;
	const bool extended = prefix == 0xE0;
	const auto code = static_cast<quint16>(scan & 0xFFu);
	for (const auto &row : kHidKeys)
	{
		if (row.winScan != code)
			continue;
		if (row.winScanPrefix == WinScanPrefix::None)
		{
			if (!extended)
				return &row;
		}
		else if (extended || row.winScanPrefix == WinScanPrefix::ExtendedOptional)
		{
			return &row;
		}
	}
	return nullptr;
}

constexpr const HidKeyRow *rowForLinuxKey(quint16 linuxKey)
{
	for (const auto &row : kHidKeys)
	{
		if (row.linuxKey == linuxKey)
			return &row;
	}
	return nullptr;
}

constexpr quint16 usageForWindowsScan(quint16 scan)
{
	const HidKeyRow *row = rowForWindowsScan(scan);
	return row ? row->usage : 0;
}

constexpr quint16 usageForLinuxKey(quint16 linuxKey)
{
	const HidKeyRow *row = rowForLinuxKey(linuxKey);
	return row ? row->usage : 0;
}

constexpr quint16 windowsScanForUsage(quint16 usage)
{
	const HidKeyRow *row = rowForUsage(usage);
	return row ? windowsScanCode(*row) : 0;
}

constexpr quint16 linuxKeyForUsage(quint16 usage)
{
	const HidKeyRow *row = rowForUsage(usage);
	return row ? row->linuxKey : 0;
}

constexpr bool isKnownUsage(quint16 usage)
{
	return usage != 0 && rowForUsage(usage) != nullptr;
}

namespace detail
{
constexpr quint16 usageForFallbackLabel(std::string_view label)
{
	for (const auto &row : kHidKeys)
	{
		if (label == std::string_view(row.fallbackLabel))
			return row.usage;
	}
	return 0;
}
} // namespace detail
} // namespace input_keys

// Aliases resolve through the table's built-in labels rather than raw usage IDs.
// Application looks up "Menu" because that is its built-in label; the static_assert
// below catches label drift that would leave any alias unresolved.
namespace hid
{
inline constexpr quint16 A = input_keys::detail::usageForFallbackLabel("A");
inline constexpr quint16 D = input_keys::detail::usageForFallbackLabel("D");
inline constexpr quint16 S = input_keys::detail::usageForFallbackLabel("S");
inline constexpr quint16 W = input_keys::detail::usageForFallbackLabel("W");
inline constexpr quint16 Enter = input_keys::detail::usageForFallbackLabel("Enter");
inline constexpr quint16 Escape = input_keys::detail::usageForFallbackLabel("Escape");
inline constexpr quint16 Tab = input_keys::detail::usageForFallbackLabel("Tab");
inline constexpr quint16 Right = input_keys::detail::usageForFallbackLabel("Right");
inline constexpr quint16 Left = input_keys::detail::usageForFallbackLabel("Left");
inline constexpr quint16 Down = input_keys::detail::usageForFallbackLabel("Down");
inline constexpr quint16 Up = input_keys::detail::usageForFallbackLabel("Up");
inline constexpr quint16 Application = input_keys::detail::usageForFallbackLabel("Menu");
inline constexpr quint16 LeftCtrl = input_keys::detail::usageForFallbackLabel("Left Ctrl");
inline constexpr quint16 LeftShift = input_keys::detail::usageForFallbackLabel("Left Shift");

static_assert(A != 0 && D != 0 && S != 0 && W != 0 && Enter != 0 && Escape != 0 && Tab != 0 && Right != 0 &&
				  Left != 0 && Down != 0 && Up != 0 && Application != 0 && LeftCtrl != 0 && LeftShift != 0,
			  "hid key aliases must resolve to canonical table rows");
} // namespace hid
