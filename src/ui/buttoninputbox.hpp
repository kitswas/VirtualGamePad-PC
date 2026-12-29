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
	 * @brief Captures a key press as a portable InputBinding.
	 *
	 * @par Platform-Specific Behavior
	 *
	 * Qt provides two native key identifiers whose meaning differs by platform:
	 *
	 * @par Linux (X11/XCB):
	 * - `nativeScanCode()` returns evdev keycodes shifted up by 8 (e.g., KEY_K = 37 is
	 *   reported as 45). The offset is removed and the code is mapped to a USB HID usage.
	 * - `nativeVirtualKey()` is not used for capture.
	 *
	 * @par Windows:
	 * - `nativeScanCode()` is a PC scan code set 1 code. Extended keys carry the 0xE0
	 *   prefix (0xE000 in Qt's value), which distinguishes right-side modifiers and
	 *   keypad Enter. The code is mapped to a USB HID usage.
	 * - `nativeVirtualKey()` is only a fallback when no scan code is available.
	 *
	 * Bindings store HID physical usages, so profiles stay portable across keyboard
	 * layouts and operating systems; injection maps them back to platform key codes
	 * at runtime.
	 *
	 * @see https://doc.qt.io/qt-6/qkeyevent.html#nativeVirtualKey
	 */
	void keyPressEvent(QKeyEvent *event) override;

	void mousePressEvent(QMouseEvent *event) override;

  private:
	InputBinding m_binding;
	const input_keys::KeyLabels *m_labels = nullptr;
	void updateDisplay();
	void clearBinding();
};
