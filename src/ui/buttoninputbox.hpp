#pragma once

#include "../settings/input_types.hpp"

#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <Qt>

namespace input_keys
{
class KeyLabels;
}

/**
 * @brief A QLineEdit subclass for capturing keyboard and mouse input for key mapping.
 *
 * This widget captures a single key press or mouse button click as a portable
 * InputBinding. Platform coding lives in input_types.hpp.
 */
class ButtonInputBox : public QLineEdit
{
	Q_OBJECT
  public:
	explicit ButtonInputBox(QWidget *parent = nullptr);
	~ButtonInputBox() override = default;

	/// @brief Returns the captured binding.
	InputBinding binding() const;

	/// @brief Sets the captured binding.
	void setBinding(const InputBinding &binding);

	/// @brief Sets the label resolver for the active keyboard layout.
	void setLabels(const input_keys::KeyLabels *labels);

  signals:
	void bindingChanged(const InputBinding &binding);

  protected:
	bool event(QEvent *event) override;

	/**
	 * @brief Captures a key press and stores the platform-native key code.
	 *
	 * @par Platform-Specific Behavior
	 *
	 * Qt provides two native key identifiers, but their meaning differs by platform:
	 *
	 * @par Linux (X11/XCB):
	 * - `nativeVirtualKey()` returns X11 keysyms (defined in X11/keysymdef.h)
	 *   - For Latin letters, these match ASCII codes (e.g., XK_k = 0x006b = 107)
	 *   - Represent the logical/semantic meaning of a key
	 * - `nativeScanCode()` returns evdev keycodes (defined in linux/input-event-codes.h)
	 *   - Hardware-oriented codes for physical key positions (e.g., KEY_K = 37)
	 *   - Used by Linux kernel input subsystem (evdev/uinput)
	 *
	 * Since KeyboardInjector uses libevdev/uinput, we use `nativeScanCode()` on Linux.
	 *
	 * @par Windows:
	 * - `nativeVirtualKey()` returns Windows virtual key codes (VK_*)
	 * - These are directly usable with SendInput API
	 *
	 * @par Example Mappings (Linux)
	 * | Key   | nativeVirtualKey() | nativeScanCode() |
	 * |-------|-------------------|------------------|
	 * | K     | 107 (XK_k)        | 37 (KEY_K)       |
	 * | A     | 97 (XK_a)         | 30 (KEY_A)       |
	 * | Enter | 0xff0d (XK_Return)| 28 (KEY_ENTER)   |
	 *
	 * @see https://doc.qt.io/qt-6/qkeyevent.html#nativeVirtualKey
	 * @see https://wiki.archlinux.org/title/Keyboard_input
	 */
	void keyPressEvent(QKeyEvent *event) override;

	void mousePressEvent(QMouseEvent *event) override;

  private:
	InputBinding m_binding;
	const input_keys::KeyLabels *m_labels = nullptr;
	void updateDisplay();
};
