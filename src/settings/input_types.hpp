#pragma once

#include "../../VGP_Data_Exchange/C/GameButtons.h"

#include <QString>
#include <Qt>
#include <cstdint>

#ifdef WIN32
#include <windows.h>
#elif defined(__linux__)
#include <linux/input.h>
#endif

/**
 * @brief Return type of platform-native keyboard codes (VK_* on Windows, KEY_* on Linux).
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
	Middle = 3
};

/**
 * A portable input binding. Keyboard codes are native to the current platform;
 * mouse buttons stay portable across platforms.
 */
struct InputBinding
{
	InputKind kind = InputKind::None;
	InputKeyCode keyCode = 0; // Native key code when kind == Key
	MouseButton mouseButton = MouseButton::None;
	QString displayName;

	bool isBound() const
	{
		if (kind == InputKind::Key)
			return keyCode != 0;
		if (kind == InputKind::MouseButton)
			return mouseButton == MouseButton::Left || mouseButton == MouseButton::Right ||
				   mouseButton == MouseButton::Middle;
		return false;
	}
};

inline InputBinding keyBinding(InputKeyCode keyCode, const QString &displayName = {})
{
	InputBinding binding;
	if (keyCode != 0)
	{
		binding.kind = InputKind::Key;
		binding.keyCode = keyCode;
		binding.displayName = displayName;
	}
	return binding;
}

inline InputBinding mouseBinding(MouseButton button, const QString &displayName = {})
{
	InputBinding binding;
	if (button != MouseButton::None)
	{
		binding.kind = InputKind::MouseButton;
		binding.mouseButton = button;
		binding.displayName = displayName;
	}
	return binding;
}

inline InputBinding bindingFromQtMouseButton(Qt::MouseButton button)
{
	switch (button)
	{
	case Qt::LeftButton:
		return mouseBinding(MouseButton::Left, "Left Button");
	case Qt::RightButton:
		return mouseBinding(MouseButton::Right, "Right Button");
	case Qt::MiddleButton:
		return mouseBinding(MouseButton::Middle, "Middle Button");
	default:
		return {};
	}
}

inline InputBinding bindingFromQtKeyEvent(quint32 nativeVirtualKey,
										  quint32 nativeScanCode,
										  const QString &displayName)
{
#ifdef __linux__
	// X11 native scan codes are evdev codes shifted up by 8.
	if (nativeScanCode <= 8)
		return {};
	return keyBinding(nativeScanCode - 8, displayName);
#else
	Q_UNUSED(nativeScanCode);
	return keyBinding(nativeVirtualKey, displayName);
#endif
}

inline MouseButton mouseButtonFromNativeCode(InputKeyCode code)
{
#ifdef WIN32
	switch (code)
	{
	case VK_LBUTTON:
		return MouseButton::Left;
	case VK_RBUTTON:
		return MouseButton::Right;
	case VK_MBUTTON:
		return MouseButton::Middle;
	default:
		return MouseButton::None;
	}
#elif defined(__linux__)
	switch (code)
	{
	case BTN_LEFT:
		return MouseButton::Left;
	case BTN_RIGHT:
		return MouseButton::Right;
	case BTN_MIDDLE:
		return MouseButton::Middle;
	default:
		return MouseButton::None;
	}
#else
	Q_UNUSED(code);
	return MouseButton::None;
#endif
}

// Native key codes fit in the low 16 bits; bits 30 and 31 tag new-format bindings.
inline constexpr quint32 kKeyBindingFlag = 0x40000000u;
inline constexpr quint32 kMouseBindingFlag = 0x80000000u;
inline constexpr quint32 kMaxNativeKeyCode = 0xFFFFu;

/**
 * Encodes a binding for profile .ini files. New writes are unambiguous; legacy
 * raw native codes stay readable through decodeBinding().
 */
inline quint32 encodeBinding(const InputBinding &binding)
{
	switch (binding.kind)
	{
	case InputKind::Key:
		return kKeyBindingFlag | binding.keyCode;
	case InputKind::MouseButton:
		return kMouseBindingFlag | static_cast<quint32>(binding.mouseButton);
	default:
		return 0;
	}
}

inline InputBinding decodeBinding(quint32 stored)
{
	if (stored == 0)
		return {};

	const bool keyFlag = (stored & kKeyBindingFlag) != 0;
	const bool mouseFlag = (stored & kMouseBindingFlag) != 0;
	if (keyFlag && mouseFlag)
		return {};

	if (keyFlag)
	{
		const quint32 keyCode = stored & ~kKeyBindingFlag;
		return keyCode <= kMaxNativeKeyCode ? keyBinding(keyCode) : InputBinding{};
	}

	if (mouseFlag)
	{
		switch (static_cast<MouseButton>(stored & 0xFFu))
		{
		case MouseButton::Left:
			return mouseBinding(MouseButton::Left);
		case MouseButton::Right:
			return mouseBinding(MouseButton::Right);
		case MouseButton::Middle:
			return mouseBinding(MouseButton::Middle);
		default:
			return {};
		}
	}

	// Legacy profiles stored raw platform codes; map known mouse codes first.
	// Linux legacy values 1/2/4 stay key codes: they are valid evdev keys and old
	// Linux mouse capture wrote the same numbers, so mouse vs key is unrecoverable.
	if (MouseButton button = mouseButtonFromNativeCode(stored); button != MouseButton::None)
		return mouseBinding(button);

	return stored <= kMaxNativeKeyCode ? keyBinding(stored) : InputBinding{};
}

/**
 * A thumbstick has two axes (X and Y)
 * Types of input:
 * - The entire thumbstick can be mapped to mouse movement
 * - Or the thumbstick directions can be mapped to keyboard keys/mouse clicks
 * */
struct ThumbstickInput
{
	bool is_mouse_move = false;					// true if the thumbstick is mapped to mouse movement
	InputBinding up{}, down{}, left{}, right{}; // up, down, left, right directions of the thumbstick
};

/**
 * A trigger can be mapped to execute an InputBinding when beyond a threshold
 */
struct TriggerInput
{
	InputBinding binding{}; // The input to execute when trigger is beyond threshold
	float threshold = 0.5f; // Button press threshold (0.0 to 1.0)
};

/**
 * Thumbstick enum
 */
enum Thumbstick
{
	Thumbstick_Left,
	Thumbstick_Right
};

/**
 * Trigger enum
 */
enum class Trigger
{
	Left,
	Right
};
