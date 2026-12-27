#include "../gamepadSim.hpp"

#include <QDebug>
#include <cmath>

GamepadInjector::GamepadInjector() : injector(nullptr)
{
	qDebug() << "GamepadInjector constructor called";

	// Initialize gamepadState with default values
	gamepadState = InjectedInputGamepadInfo{};
	gamepadState.Buttons(static_cast<WinRTGamepadButtons>(0));
	gamepadState.LeftThumbstickX(0.0);
	gamepadState.LeftThumbstickY(0.0);
	gamepadState.RightThumbstickX(0.0);
	gamepadState.RightThumbstickY(0.0);
	gamepadState.LeftTrigger(0.0);
	gamepadState.RightTrigger(0.0);

	try
	{
		injector = InputInjector::TryCreate();
		if (injector == nullptr)
		{
			qCritical() << "Failed to create input injector.";
			// Throw an exception to signal the failure to the caller
			throw std::runtime_error("Failed to create input injector.");
		}
		else
		{
			injector.InitializeGamepadInjection();
			qInfo() << "Input injector created successfully and initialized for gamepad injection.";
		}
	}
	catch (const winrt::hresult_error &ex)
	{
		qCritical() << "Exception while creating gamepad injector:"
					<< QString::fromWCharArray(ex.message().c_str());
		injector = nullptr;
		throw std::runtime_error("WinRT error while creating gamepad injector: " +
								 QString::fromWCharArray(ex.message().c_str()).toStdString());
	}
	catch (...)
	{
		qCritical() << "Unknown exception while creating gamepad injector.";
		injector = nullptr;
	}
}

GamepadInjector::~GamepadInjector()
{
	qDebug() << "GamepadInjector destructor called";
	try
	{
		injector.UninitializeGamepadInjection();
		injector = nullptr; // Clear the injector to avoid dangling pointer
		qInfo() << "Gamepad injection uninitialized successfully.";
	}
	catch (...)
	{
		qDebug() << "Failed to uninitialize gamepad injection";
	}
}

void GamepadInjector::update(const InjectedInputGamepadInfo &state)
{
	gamepadState = state;
}

void GamepadInjector::pressButton(WinRTGamepadButtons button)
{
	gamepadState.Buttons(static_cast<WinRTGamepadButtons>(static_cast<uint32_t>(gamepadState.Buttons()) |
														  static_cast<uint32_t>(button)));
}

void GamepadInjector::releaseButton(WinRTGamepadButtons button)
{
	gamepadState.Buttons(static_cast<WinRTGamepadButtons>(static_cast<uint32_t>(gamepadState.Buttons()) &
														  ~static_cast<uint32_t>(button)));
}

void GamepadInjector::inject()
{
	if (!injector)
		return;

	try
	{
		injector.InjectGamepadInput(gamepadState);
		injectionFailureLogged = false;
	}
	catch (const winrt::hresult_error &error)
	{
		if (!injectionFailureLogged)
		{
			qWarning() << "Failed to inject gamepad input:"
					   << QString::fromWCharArray(error.message().c_str());
			injectionFailureLogged = true;
		}
	}
	catch (const std::exception &error)
	{
		if (!injectionFailureLogged)
		{
			qWarning() << "Failed to inject gamepad input:" << error.what();
			injectionFailureLogged = true;
		}
	}
	catch (...)
	{
		if (!injectionFailureLogged)
		{
			qWarning() << "Failed to inject gamepad input: unknown error";
			injectionFailureLogged = true;
		}
	}
}
