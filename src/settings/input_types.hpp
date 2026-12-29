#pragma once

#include "gamepad_types.hpp"
#include "input_keys.hpp"

#include <QString>
#include <Qt>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#ifdef WIN32
#include <windows.h>
#elif defined(__linux__)
#include <linux/input.h>
#endif

/**
 * @brief Platform-native keyboard/scan code used at injection time.
 */
using InputKeyCode = quint32;

enum class InputKind : uint8_t
{
	None,
	Key,
	MouseButton
};

enum class MouseButton : uint8_t
{
	None = 0,
	Left = 1,
	Right = 2,
	Middle = 3,
	Count
};

#ifdef WIN32
inline constexpr InputKeyCode kMouseNativeLeft = VK_LBUTTON;
inline constexpr InputKeyCode kMouseNativeRight = VK_RBUTTON;
inline constexpr InputKeyCode kMouseNativeMiddle = VK_MBUTTON;
#elif defined(__linux__)
inline constexpr InputKeyCode kMouseNativeLeft = BTN_LEFT;
inline constexpr InputKeyCode kMouseNativeRight = BTN_RIGHT;
inline constexpr InputKeyCode kMouseNativeMiddle = BTN_MIDDLE;
#else
inline constexpr InputKeyCode kMouseNativeLeft = 0;
inline constexpr InputKeyCode kMouseNativeRight = 0;
inline constexpr InputKeyCode kMouseNativeMiddle = 0;
#endif

struct MouseButtonInfo
{
	MouseButton button;
	const char *token; // Portable profile token, encoded as "mouse:<token>"
	Qt::MouseButton qtButton;
	const char *label;
	bool valid;
	InputKeyCode nativeCode;
};

inline constexpr auto kMouseButtons = std::to_array<MouseButtonInfo>({
	{MouseButton::None, nullptr, Qt::NoButton, nullptr, false, 0},
	{MouseButton::Left, "left", Qt::LeftButton, "Left Click", true, kMouseNativeLeft},
	{MouseButton::Right, "right", Qt::RightButton, "Right Click", true, kMouseNativeRight},
	{MouseButton::Middle, "middle", Qt::MiddleButton, "Middle Click", true, kMouseNativeMiddle},
});

inline constexpr std::size_t kMouseButtonCount = kMouseButtons.size();

namespace mouse_button_detail
{
constexpr bool tableIsComplete()
{
	if (kMouseButtonCount != static_cast<std::size_t>(MouseButton::Count))
		return false;
	for (std::size_t i = 0; i < kMouseButtonCount; ++i)
	{
		if (static_cast<std::size_t>(kMouseButtons[i].button) != i)
			return false;
	}
	return true;
}
} // namespace mouse_button_detail
static_assert(mouse_button_detail::tableIsComplete(),
			  "MouseButtonInfo table must cover every MouseButton enumerator");

constexpr const MouseButtonInfo *mouseButtonInfo(MouseButton button)
{
	for (const auto &info : kMouseButtons)
	{
		if (info.button == button)
			return info.valid ? &info : nullptr;
	}
	return nullptr;
}

constexpr MouseButton mouseButtonFromQtButton(Qt::MouseButton button)
{
	for (const auto &info : kMouseButtons)
	{
		if (info.valid && info.qtButton == button)
			return info.button;
	}
	return MouseButton::None;
}

inline MouseButton mouseButtonFromToken(const QString &token)
{
	for (const auto &info : kMouseButtons)
	{
		if (info.valid && token.compare(QString::fromLatin1(info.token), Qt::CaseInsensitive) == 0)
			return info.button;
	}
	return MouseButton::None;
}

/**
 * A portable input binding. Keyboard keys use USB HID physical usage IDs;
 * mouse buttons stay portable enum values.
 */
struct InputBinding
{
	InputKind kind = InputKind::None;
	quint16 keyUsage = 0; // USB HID usage when kind == Key
	MouseButton mouseButton = MouseButton::None;

	bool isBound() const
	{
		if (kind == InputKind::Key)
			return input_keys::isKnownUsage(keyUsage);
		if (kind == InputKind::MouseButton)
			return mouseButtonInfo(mouseButton) != nullptr;
		return false;
	}

	friend constexpr bool operator==(const InputBinding &, const InputBinding &) = default;
};

inline InputBinding keyBinding(quint16 keyUsage)
{
	InputBinding binding;
	if (input_keys::isKnownUsage(keyUsage))
	{
		binding.kind = InputKind::Key;
		binding.keyUsage = keyUsage;
	}
	return binding;
}

inline InputBinding mouseBinding(MouseButton button)
{
	InputBinding binding;
	if (const MouseButtonInfo *info = mouseButtonInfo(button))
	{
		binding.kind = InputKind::MouseButton;
		binding.mouseButton = info->button;
	}
	return binding;
}

inline InputBinding bindingFromQtMouseButton(Qt::MouseButton button)
{
	return mouseBinding(mouseButtonFromQtButton(button));
}

#ifdef WIN32
inline InputBinding windowsKeyBinding(quint32 virtualKey, quint32 nativeScanCode)
{
	// Prefer the event's scan code: it distinguishes right-side modifiers and keypad Enter,
	// which MapVirtualKeyW collapses to their left/main virtual-key counterparts.
	auto scan = static_cast<quint16>(nativeScanCode);
	if (scan == 0)
		scan = static_cast<quint16>(MapVirtualKeyW(static_cast<WORD>(virtualKey), MAPVK_VK_TO_VSC_EX));
	const quint16 usage = input_keys::usageForWindowsScan(scan);
	return keyBinding(usage);
}
#endif

inline InputBinding bindingFromQtKeyEvent(quint32 nativeVirtualKey, quint32 nativeScanCode)
{
#ifdef __linux__
	Q_UNUSED(nativeVirtualKey);
	if (nativeScanCode <= input_keys::kX11ScanCodeOffset)
		return {};
	const quint16 usage =
		input_keys::usageForLinuxKey(static_cast<quint16>(nativeScanCode - input_keys::kX11ScanCodeOffset));
	return keyBinding(usage);
#elif defined(WIN32)
	return windowsKeyBinding(nativeVirtualKey, nativeScanCode);
#else
	Q_UNUSED(nativeVirtualKey);
	Q_UNUSED(nativeScanCode);
	return {};
#endif
}

inline InputKeyCode nativeKeyCode(const InputBinding &binding)
{
	if (binding.kind != InputKind::Key || !binding.isBound())
		return 0;
#ifdef WIN32
	return input_keys::windowsScanForUsage(binding.keyUsage);
#elif defined(__linux__)
	return input_keys::linuxKeyForUsage(binding.keyUsage);
#else
	return 0;
#endif
}

inline MouseButton mouseButtonFromNativeCode(InputKeyCode code)
{
	if (code == 0)
		return MouseButton::None;
	for (const auto &info : kMouseButtons)
	{
		if (info.valid && info.nativeCode == code)
			return info.button;
	}
	return MouseButton::None;
}

inline constexpr quint32 kMaxNativeKeyCode = 0xFFFFu;
inline constexpr const char *kProfileSchemaVersionKey = "schema_version";
inline constexpr int kProfileSchemaVersion = 2;

inline constexpr QLatin1StringView kMouseTokenPrefix("mouse:");
inline constexpr QLatin1StringView kKeyTokenPrefix("key:");
inline constexpr QLatin1StringView kHexPrefix("0x");

/**
 * Schema v2 profile token: "key:0x<HID usage>" or "mouse:left|right|middle".
 */
inline QString encodeBinding(const InputBinding &binding)
{
	if (!binding.isBound())
		return {};
	if (binding.kind == InputKind::MouseButton)
	{
		const MouseButtonInfo *info = mouseButtonInfo(binding.mouseButton);
		if (!info)
			return {};
		return QStringLiteral("mouse:%1").arg(QString::fromLatin1(info->token));
	}
	return QStringLiteral("key:0x%1").arg(binding.keyUsage, 4, 16, QLatin1Char('0'));
}

inline InputBinding decodeBinding(const QString &token)
{
	const QString value = token.trimmed();
	if (value.startsWith(kMouseTokenPrefix, Qt::CaseInsensitive))
		return mouseBinding(mouseButtonFromToken(value.mid(kMouseTokenPrefix.size())));
	if (value.startsWith(kKeyTokenPrefix, Qt::CaseInsensitive))
	{
		QString number = value.mid(kKeyTokenPrefix.size());
		if (number.startsWith(kHexPrefix, Qt::CaseInsensitive))
			number = number.mid(kHexPrefix.size());
		bool ok = false;
		const uint usage = number.toUInt(&ok, 16);
		if (ok && usage <= std::numeric_limits<quint16>::max())
			return keyBinding(static_cast<quint16>(usage));
	}
	return {};
}

/**
 * Schema v1 migration: raw platform codes written by older builds.
 */
inline InputBinding decodeLegacyBinding(quint32 stored)
{
	if (stored == 0 || stored > kMaxNativeKeyCode)
		return {};

	if (MouseButton button = mouseButtonFromNativeCode(stored); button != MouseButton::None)
		return mouseBinding(button);

#ifdef WIN32
	// Legacy values are virtual-key codes; map them to scan codes.
	return windowsKeyBinding(stored, 0);
#elif defined(__linux__)
	// Old Linux Qt mouse values 1/2/4 stay keys: valid evdev codes overlap them.
	return keyBinding(input_keys::usageForLinuxKey(static_cast<quint16>(stored)));
#else
	return {};
#endif
}

/**
 * A thumbstick has two axes (X and Y)
 * Types of input:
 * - The entire thumbstick can be mapped to mouse movement
 * - Or the thumbstick directions can be mapped to keyboard keys/mouse clicks
 * */
struct ThumbstickInput
{
	bool is_mouse_move = false; // true if the thumbstick is mapped to mouse movement
	InputBinding up{};			// up direction of the thumbstick
	InputBinding down{};		// down direction of the thumbstick
	InputBinding left{};		// left direction of the thumbstick
	InputBinding right{};		// right direction of the thumbstick
};

inline constexpr float kDefaultTriggerThreshold = 0.5f;

inline float normalizeTriggerThreshold(float value)
{
	if (!std::isfinite(value))
		return kDefaultTriggerThreshold;
	return std::clamp(value, 0.0f, 1.0f);
}

/**
 * A trigger can be mapped to execute an InputBinding when beyond a threshold
 */
struct TriggerInput
{
	InputBinding binding{};						// The input to execute when trigger is beyond threshold
	float threshold = kDefaultTriggerThreshold; // Button press threshold (0.0 to 1.0)
};
