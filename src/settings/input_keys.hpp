#pragma once

#include <QtGlobal>
#include <cstddef>

namespace hid
{
inline constexpr quint16 A = 0x04;
inline constexpr quint16 D = 0x07;
inline constexpr quint16 S = 0x16;
inline constexpr quint16 W = 0x1A;
inline constexpr quint16 Enter = 0x28;
inline constexpr quint16 Escape = 0x29;
inline constexpr quint16 Tab = 0x2B;
inline constexpr quint16 Right = 0x4F;
inline constexpr quint16 Left = 0x50;
inline constexpr quint16 Down = 0x51;
inline constexpr quint16 Up = 0x52;
inline constexpr quint16 Application = 0x65;
inline constexpr quint16 LeftCtrl = 0xE0;
inline constexpr quint16 LeftShift = 0xE1;
} // namespace hid

namespace input_keys
{
struct HidKeyRow
{
	quint16 usage;	  // USB HID Keyboard/Keypad page (0x07) usage ID
	quint16 winScan;  // PC scan code set 1; high byte 0xE0 marks extended keys
	quint16 linuxKey; // Linux evdev KEY_* code
};

// clang-format off
inline constexpr HidKeyRow kHidKeys[] = {
	{0x04, 0x1E, 30},  // A
	{0x05, 0x30, 48},  // B
	{0x06, 0x2E, 46},  // C
	{0x07, 0x20, 32},  // D
	{0x08, 0x12, 18},  // E
	{0x09, 0x21, 33},  // F
	{0x0A, 0x22, 34},  // G
	{0x0B, 0x23, 35},  // H
	{0x0C, 0x17, 23},  // I
	{0x0D, 0x24, 36},  // J
	{0x0E, 0x25, 37},  // K
	{0x0F, 0x26, 38},  // L
	{0x10, 0x32, 50},  // M
	{0x11, 0x31, 49},  // N
	{0x12, 0x18, 24},  // O
	{0x13, 0x19, 25},  // P
	{0x14, 0x10, 16},  // Q
	{0x15, 0x13, 19},  // R
	{0x16, 0x1F, 31},  // S
	{0x17, 0x14, 20},  // T
	{0x18, 0x16, 22},  // U
	{0x19, 0x2F, 47},  // V
	{0x1A, 0x11, 17},  // W
	{0x1B, 0x2D, 45},  // X
	{0x1C, 0x15, 21},  // Y
	{0x1D, 0x2C, 44},  // Z
	{0x1E, 0x02, 2},   // 1
	{0x1F, 0x03, 3},   // 2
	{0x20, 0x04, 4},   // 3
	{0x21, 0x05, 5},   // 4
	{0x22, 0x06, 6},   // 5
	{0x23, 0x07, 7},   // 6
	{0x24, 0x08, 8},   // 7
	{0x25, 0x09, 9},   // 8
	{0x26, 0x0A, 10},  // 9
	{0x27, 0x0B, 11},  // 0
	{0x28, 0x1C, 28},  // Enter
	{0x29, 0x01, 1},   // Escape
	{0x2A, 0x0E, 14},  // Backspace
	{0x2B, 0x0F, 15},  // Tab
	{0x2C, 0x39, 57},  // Space
	{0x2D, 0x0C, 12},  // Minus
	{0x2E, 0x0D, 13},  // Equal
	{0x2F, 0x1A, 26},  // LeftBracket
	{0x30, 0x1B, 27},  // RightBracket
	{0x31, 0x2B, 43},  // Backslash
	{0x33, 0x27, 39},  // Semicolon
	{0x34, 0x28, 40},  // Quote
	{0x35, 0x29, 41},  // Grave
	{0x36, 0x33, 51},  // Comma
	{0x37, 0x34, 52},  // Period
	{0x38, 0x35, 53},  // Slash
	{0x39, 0x3A, 58},  // CapsLock
	{0x3A, 0x3B, 59},  // F1
	{0x3B, 0x3C, 60},  // F2
	{0x3C, 0x3D, 61},  // F3
	{0x3D, 0x3E, 62},  // F4
	{0x3E, 0x3F, 63},  // F5
	{0x3F, 0x40, 64},  // F6
	{0x40, 0x41, 65},  // F7
	{0x41, 0x42, 66},  // F8
	{0x42, 0x43, 67},  // F9
	{0x43, 0x44, 68},  // F10
	{0x44, 0x57, 87},  // F11
	{0x45, 0x58, 88},  // F12
	{0x46, 0xE037, 99},   // PrintScreen
	{0x47, 0x46, 70},     // ScrollLock
	{0x49, 0xE052, 110},  // Insert
	{0x4A, 0xE047, 102},  // Home
	{0x4B, 0xE049, 104},  // PageUp
	{0x4C, 0xE053, 111},  // Delete
	{0x4D, 0xE04F, 107},  // End
	{0x4E, 0xE051, 109},  // PageDown
	{0x4F, 0xE04D, 106},  // Right
	{0x50, 0xE04B, 105},  // Left
	{0x51, 0xE050, 108},  // Down
	{0x52, 0xE048, 103},  // Up
	{0x53, 0x45, 69},     // NumLock
	{0x54, 0xE035, 98},   // KeypadSlash
	{0x55, 0x37, 55},     // KeypadAsterisk
	{0x56, 0x4A, 74},     // KeypadMinus
	{0x57, 0x4E, 78},     // KeypadPlus
	{0x58, 0xE01C, 96},   // KeypadEnter
	{0x59, 0x4F, 79},     // Keypad1
	{0x5A, 0x50, 80},     // Keypad2
	{0x5B, 0x51, 81},     // Keypad3
	{0x5C, 0x4B, 75},     // Keypad4
	{0x5D, 0x4C, 76},     // Keypad5
	{0x5E, 0x4D, 77},     // Keypad6
	{0x5F, 0x47, 71},     // Keypad7
	{0x60, 0x48, 72},     // Keypad8
	{0x61, 0x49, 73},     // Keypad9
	{0x62, 0x52, 82},     // Keypad0
	{0x63, 0x53, 83},     // KeypadPeriod
	{0x64, 0x56, 86},     // NonUSBackslash
	{0x65, 0xE05D, 127},  // Application
	{0xE0, 0x1D, 29},     // LeftCtrl
	{0xE1, 0x2A, 42},     // LeftShift
	{0xE2, 0x38, 56},     // LeftAlt
	{0xE3, 0xE05B, 125},  // LeftGUI
	{0xE4, 0xE01D, 97},   // RightCtrl
	{0xE5, 0x36, 54},     // RightShift
	{0xE6, 0xE038, 100},  // RightAlt
	{0xE7, 0xE05C, 126},  // RightGUI
};
// clang-format on

inline quint16 usageForWindowsScan(quint16 scan)
{
	for (const auto &row : kHidKeys)
	{
		if (row.winScan == scan)
			return row.usage;
	}
	return 0;
}

inline quint16 usageForLinuxKey(quint16 linuxKey)
{
	for (const auto &row : kHidKeys)
	{
		if (row.linuxKey == linuxKey)
			return row.usage;
	}
	return 0;
}

inline quint16 windowsScanForUsage(quint16 usage)
{
	for (const auto &row : kHidKeys)
	{
		if (row.usage == usage)
			return row.winScan;
	}
	return 0;
}

inline quint16 linuxKeyForUsage(quint16 usage)
{
	for (const auto &row : kHidKeys)
	{
		if (row.usage == usage)
			return row.linuxKey;
	}
	return 0;
}

inline bool isKnownUsage(quint16 usage)
{
	return usage != 0 && windowsScanForUsage(usage) != 0;
}
} // namespace input_keys
