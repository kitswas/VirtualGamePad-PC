#include "executor.hpp"

#include "../settings/input_types.hpp"
#include "../settings/settings_singleton.hpp"
#include "../simulation/gamepadSim.hpp"
#include "../simulation/keyboardSim.hpp"
#include "../simulation/mouseSim.hpp"

#include <QApplication>
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <errno.h>
#include <string>

/**
 * Converts a circular position (x,y with radius=1) to square coordinates.
 * This allows diagonal movement to reach (1,1) instead of (0.71,0.71).
 */
std::pair<float, float> circleToSquare(float x, float y)
{
	// Fast path for common cases
	if (x == 0.0f && y == 0.0f)
		return {0.0f, 0.0f};

	float magnitude = std::sqrt(x * x + y * y);
	if (magnitude == 0.0f)
		return {0.0f, 0.0f};

	// Normalize coordinates
	float nx = x / magnitude;
	float ny = y / magnitude;

	// Calculate scaling factor
	float scale = (std::abs(nx) > std::abs(ny)) ? (1.0f / std::abs(nx)) : (1.0f / std::abs(ny));

	// Apply magnitude limits and return
	float clampedMagnitude = std::min(magnitude, 1.0f);
	return {nx * scale * clampedMagnitude, ny * scale * clampedMagnitude};
}

/**
 * Gamepad buttons in wire order: flag and display name. Drives debug naming,
 * the keymap loop, and platform gamepad injection.
 */
struct GamepadButtonInfo
{
	GamepadButtons flag;
	const char *name;
};
constexpr GamepadButtonInfo kGamepadButtons[] = {{GamepadButtons_Menu, "Menu"},
												 {GamepadButtons_View, "View"},
												 {GamepadButtons_A, "A"},
												 {GamepadButtons_B, "B"},
												 {GamepadButtons_X, "X"},
												 {GamepadButtons_Y, "Y"},
												 {GamepadButtons_DPadUp, "DPadUp"},
												 {GamepadButtons_DPadDown, "DPadDown"},
												 {GamepadButtons_DPadLeft, "DPadLeft"},
												 {GamepadButtons_DPadRight, "DPadRight"},
												 {GamepadButtons_LeftShoulder, "LeftShoulder"},
												 {GamepadButtons_RightShoulder, "RightShoulder"},
												 {GamepadButtons_LeftThumbstick, "LeftThumbstick"},
												 {GamepadButtons_RightThumbstick, "RightThumbstick"}};

#ifdef _WIN32
WinRTGamepadButtons winRtButton(GamepadButtons button)
{
	switch (button)
	{
	case GamepadButtons_None:
		return WinRTGamepadButtons::None;
	case GamepadButtons_Menu:
		return WinRTGamepadButtons::Menu;
	case GamepadButtons_View:
		return WinRTGamepadButtons::View;
	case GamepadButtons_A:
		return WinRTGamepadButtons::A;
	case GamepadButtons_B:
		return WinRTGamepadButtons::B;
	case GamepadButtons_X:
		return WinRTGamepadButtons::X;
	case GamepadButtons_Y:
		return WinRTGamepadButtons::Y;
	case GamepadButtons_DPadUp:
		return WinRTGamepadButtons::DPadUp;
	case GamepadButtons_DPadDown:
		return WinRTGamepadButtons::DPadDown;
	case GamepadButtons_DPadLeft:
		return WinRTGamepadButtons::DPadLeft;
	case GamepadButtons_DPadRight:
		return WinRTGamepadButtons::DPadRight;
	case GamepadButtons_LeftShoulder:
		return WinRTGamepadButtons::LeftShoulder;
	case GamepadButtons_RightShoulder:
		return WinRTGamepadButtons::RightShoulder;
	case GamepadButtons_LeftThumbstick:
		return WinRTGamepadButtons::LeftThumbstick;
	case GamepadButtons_RightThumbstick:
		return WinRTGamepadButtons::RightThumbstick;
	}
	return WinRTGamepadButtons::None;
}
#elif defined(__linux__)
uint16_t linuxButtonCode(GamepadButtons button)
{
	switch (button)
	{
	case GamepadButtons_None:
		return 0;
	case GamepadButtons_Menu:
		return BTN_START;
	case GamepadButtons_View:
		return BTN_SELECT;
	case GamepadButtons_A:
		return BTN_A;
	case GamepadButtons_B:
		return BTN_B;
	case GamepadButtons_X:
		return BTN_X;
	case GamepadButtons_Y:
		return BTN_Y;
	case GamepadButtons_DPadUp:
		return BTN_DPAD_UP;
	case GamepadButtons_DPadDown:
		return BTN_DPAD_DOWN;
	case GamepadButtons_DPadLeft:
		return BTN_DPAD_LEFT;
	case GamepadButtons_DPadRight:
		return BTN_DPAD_RIGHT;
	case GamepadButtons_LeftShoulder:
		return BTN_TL;
	case GamepadButtons_RightShoulder:
		return BTN_TR;
	case GamepadButtons_LeftThumbstick:
		return BTN_THUMBL;
	case GamepadButtons_RightThumbstick:
		return BTN_THUMBR;
	}
	return 0;
}
#endif

std::string getButtonNames(uint32_t buttons)
{
	std::string names;
	for (const auto &info : kGamepadButtons)
	{
		if (buttons & info.flag)
		{
			if (!names.empty())
				names += " | ";
			names += info.name;
		}
	}
	return names.empty() ? "None" : names;
}

ParseResult parse_gamepad_state(const char *data, size_t len)
{
	ParseResult result;
	result.reading.buttons_up = 0;
	result.reading.buttons_down = 0;
	result.reading.left_trigger = 0;
	result.reading.right_trigger = 0;
	result.reading.left_thumbstick_x = 0;
	result.reading.left_thumbstick_y = 0;
	result.reading.right_thumbstick_x = 0;
	result.reading.right_thumbstick_y = 0;
	result.bytes_consumed = 0;
	result.success = false;

	// Deserialize the data
	size_t decoded_octects = vgp_data_exchange_gamepad_reading_unmarshal(&result.reading, data, len);

	// When the return is zero then errno is set to one of the following 3 values:
	// EWOULDBLOCK on incomplete data, EFBIG on a breach of either colfer_size_max
	// or colfer_list_max and EILSEQ on schema mismatch.
	if (decoded_octects == 0)
	{
		if (errno == EWOULDBLOCK)
		{
			result.failure_reason = ParseResult::FailureReason::IncompleteData;
		}
		else if (errno == EFBIG)
		{
			result.failure_reason = ParseResult::FailureReason::DataTooLarge;
			qWarning() << "Data too large to process";
		}
		else if (errno == EILSEQ)
		{
			result.failure_reason = ParseResult::FailureReason::SchemaMismatch;
			qWarning() << "Schema mismatch detected";
		}
		else
		{
			qWarning() << "Unknown error occurred during deserialization";
		}
		return result;
	}

	result.bytes_consumed = decoded_octects;
	result.success = true;

#ifdef QT_DEBUG
	// Log the gamepad state
	qDebug() << "Gamepad state:"
			 << "\nButtons up: " << getButtonNames(result.reading.buttons_up).c_str()
			 << "\nButtons down: " << getButtonNames(result.reading.buttons_down).c_str()
			 << "\nLeft trigger: " << result.reading.left_trigger
			 << "\nRight trigger: " << result.reading.right_trigger
			 << "\nLeft thumbstick x: " << result.reading.left_thumbstick_x
			 << "\nLeft thumbstick y: " << result.reading.left_thumbstick_y
			 << "\nRight thumbstick x: " << result.reading.right_thumbstick_x
			 << "\nRight thumbstick y: " << result.reading.right_thumbstick_y;
#endif

	return result;
}

KeyboardMouseExecutor::KeyboardMouseExecutor()
{
	try
	{
		m_keyboardInjector = std::make_unique<KeyboardInjector>();
		m_mouseInjector = std::make_unique<MouseInjector>();
	}
	catch (const std::exception &e)
	{
		qCritical() << "Failed to initialize input injectors:" << e.what();
		throw;
	}
}

void KeyboardMouseExecutor::setMouseButton(MouseButton button, bool down)
{
	auto apply = [this, down](auto downMethod, auto upMethod)
	{
		if (down)
			(m_mouseInjector.get()->*downMethod)();
		else
			(m_mouseInjector.get()->*upMethod)();
	};
	switch (button)
	{
	case MouseButton::Left:
		apply(&MouseInjector::leftDown, &MouseInjector::leftUp);
		break;
	case MouseButton::Right:
		apply(&MouseInjector::rightDown, &MouseInjector::rightUp);
		break;
	case MouseButton::Middle:
		apply(&MouseInjector::middleDown, &MouseInjector::middleUp);
		break;
	default:
		qWarning() << "Unknown mouse button" << (down ? "pressed" : "released");
		break;
	}
}

void KeyboardMouseExecutor::handleButtonDown(const InputBinding &binding)
{
	switch (binding.kind)
	{
	case InputKind::MouseButton:
		setMouseButton(binding.mouseButton, true);
		break;
	case InputKind::Key:
	{
		const InputKeyCode nativeCode = nativeKeyCode(binding);
		if (nativeCode != 0)
			m_keyboardInjector->keyDown(nativeCode);
		else
			qWarning() << "Unsupported key binding usage:" << binding.keyUsage;
		break;
	}
	default:
		break;
	}
}

void KeyboardMouseExecutor::handleButtonUp(const InputBinding &binding)
{
	switch (binding.kind)
	{
	case InputKind::MouseButton:
		setMouseButton(binding.mouseButton, false);
		break;
	case InputKind::Key:
	{
		const InputKeyCode nativeCode = nativeKeyCode(binding);
		if (nativeCode != 0)
			m_keyboardInjector->keyUp(nativeCode);
		else
			qWarning() << "Unsupported key binding usage:" << binding.keyUsage;
		break;
	}
	default:
		break;
	}
}

void KeyboardMouseExecutor::handleThumbstickInput(const ThumbstickInput &thumbstick,
												  float x_value,
												  float y_value,
												  double threshold)
{
	// Convert circular area to square area
	auto [squareX, squareY] = circleToSquare(x_value, y_value);

	if (thumbstick.is_mouse_move)
	{
		// Mouse movement code
		auto offsetX = static_cast<int>(
			squareX * static_cast<float>(SettingsSingleton::instance().mouseSensitivity()));
		auto offsetY = static_cast<int>(
			squareY * static_cast<float>(SettingsSingleton::instance().mouseSensitivity()));

		// Only move if offset is above threshold
		if (double thresholdPixels =
				threshold * static_cast<double>(SettingsSingleton::instance().mouseSensitivity());
			std::abs(offsetX) < thresholdPixels && std::abs(offsetY) < thresholdPixels)
			return;

		// qDebug() << "Moving mouse by offset:" << offsetX << "," << offsetY;

		// Break movement into steps for smooth movement
		int maxSteps = std::max(std::abs(offsetX), std::abs(offsetY));
		if (maxSteps > 0)
		{
			for (int step = 1; step <= maxSteps; ++step)
			{
				int stepX = (offsetX * step) / maxSteps - (offsetX * (step - 1)) / maxSteps;
				int stepY = (offsetY * step) / maxSteps - (offsetY * (step - 1)) / maxSteps;
				// qDebug() << "Moving mouse by step:" << stepX << "," << stepY;
				m_mouseInjector->moveMouseByOffset(stepX, stepY);
			}
		}
	}
	else
	{
		// Direction handling
		if (x_value > threshold)
			handleButtonDown(thumbstick.right);
		else if (x_value < -threshold)
			handleButtonDown(thumbstick.left);
		else
		{
			handleButtonUp(thumbstick.right);
			handleButtonUp(thumbstick.left);
		}

		if (y_value > threshold)
			handleButtonDown(thumbstick.down);
		else if (y_value < -threshold)
			handleButtonDown(thumbstick.up);
		else
		{
			handleButtonUp(thumbstick.down);
			handleButtonUp(thumbstick.up);
		}
	}
}

void KeyboardMouseExecutor::handleTriggerInput(const TriggerInput &trigger, float trigger_value)
{
	if (trigger_value >= trigger.threshold)
	{
		handleButtonDown(trigger.binding);
	}
	else
	{
		handleButtonUp(trigger.binding);
	}
}

bool KeyboardMouseExecutor::inject_gamepad_state(vgp_data_exchange_gamepad_reading const &reading)
{
	// Handle button input using active keymap profile
	const auto &profile = SettingsSingleton::instance().activeKeymapProfile();
	for (const auto &info : kGamepadButtons)
	{
		const InputBinding &binding = profile.buttonBinding(info.flag);
		if (!binding.isBound())
			continue;
		if (reading.buttons_down & info.flag)
			handleButtonDown(binding);
		if (reading.buttons_up & info.flag)
			handleButtonUp(binding);
	}

	handleThumbstickInput(profile.thumbstickInput(Thumbstick::Left),
						  reading.left_thumbstick_x,
						  reading.left_thumbstick_y,
						  THRESHOLD);

	handleThumbstickInput(profile.thumbstickInput(Thumbstick::Right),
						  reading.right_thumbstick_x,
						  reading.right_thumbstick_y,
						  THRESHOLD);

	handleTriggerInput(profile.triggerInput(Trigger::Left), reading.left_trigger);
	handleTriggerInput(profile.triggerInput(Trigger::Right), reading.right_trigger);

	return true;
}

bool GamepadExecutor::inject_gamepad_state(vgp_data_exchange_gamepad_reading const &reading)
{
#ifdef _WIN32
	using enum winrt::Windows::Gaming::Input::GamepadButtons;
	// Create a new state to update thumbsticks and triggers
	InjectedInputGamepadInfo newState;
	newState.Buttons(None);

	// Set thumbstick values, invert Y-axis
	newState.LeftThumbstickX(reading.left_thumbstick_x);
	newState.LeftThumbstickY(-reading.left_thumbstick_y);
	newState.RightThumbstickX(reading.right_thumbstick_x);
	newState.RightThumbstickY(-reading.right_thumbstick_y);

	// Set trigger values
	newState.LeftTrigger(reading.left_trigger);
	newState.RightTrigger(reading.right_trigger);

	// Update the gamepad state
	m_injector.update(newState);

	// Then call the button handling logic, because it affects the state

	// Handle button presses, then releases
	for (const auto &info : kGamepadButtons)
		if (reading.buttons_down & info.flag)
			m_injector.pressButton(winRtButton(info.flag));
	for (const auto &info : kGamepadButtons)
		if (reading.buttons_up & info.flag)
			m_injector.releaseButton(winRtButton(info.flag));

#elif defined(__linux__)
	// Linux implementation using libevdev

	// Set thumbstick and trigger values
	m_injector.setThumbsticks(reading.left_thumbstick_x,
							  -reading.left_thumbstick_y,
							  reading.right_thumbstick_x,
							  -reading.right_thumbstick_y);
	m_injector.setTriggers(reading.left_trigger, reading.right_trigger);

	// Handle button presses, then releases
	for (const auto &info : kGamepadButtons)
		if (reading.buttons_down & info.flag)
			m_injector.pressButton(linuxButtonCode(info.flag));
	for (const auto &info : kGamepadButtons)
		if (reading.buttons_up & info.flag)
			m_injector.releaseButton(linuxButtonCode(info.flag));
#endif

	// Inject the current state
	m_injector.inject();

	return true;
}
