#include "../keyboardSim.hpp"

#include <QDebug>

namespace
{
WORD scanCodeOf(quint32 nativeScanCode)
{
	return static_cast<WORD>(nativeScanCode & 0xFFu);
}

bool isExtendedScanCode(quint32 nativeScanCode)
{
	return (nativeScanCode & 0xE000u) != 0;
}
} // namespace

KeyboardInjector::KeyboardInjector()
{
	// No initialization needed for Windows
}

KeyboardInjector::~KeyboardInjector()
{
	// No cleanup needed for Windows
}

/**
 * @brief Adds the scan code to the input structure.
 *
 * @details
 * Sending physical scan codes keeps injection independent of keyboard layout.
 * Extended keys carry the 0xE0 marker in the high byte of nativeScanCode.
 */
void KeyboardInjector::addScanCode(INPUT &input, quint32 nativeScanCode)
{
	input.ki.wScan = scanCodeOf(nativeScanCode);
	input.ki.dwFlags |= KEYEVENTF_SCANCODE;
	if (isExtendedScanCode(nativeScanCode))
		input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
}

void KeyboardInjector::sendInputs(UINT count, INPUT *inputs)
{
	if (SendInput(count, inputs, sizeof(INPUT)) == count)
	{
		injectionFailureLogged = false;
		return;
	}
	if (!injectionFailureLogged)
	{
		qWarning() << "Failed to inject keyboard input:" << GetLastError();
		injectionFailureLogged = true;
	}
}

void KeyboardInjector::pressKey(quint32 nativeScanCode)
{
	INPUT input = {};
	input.type = INPUT_KEYBOARD;
	addScanCode(input, nativeScanCode);
	sendInputs(1, &input);
	// Wait
	Sleep(PRESS_INTERVAL);
	// Release the key
	input.ki.dwFlags |= KEYEVENTF_KEYUP;
	sendInputs(1, &input);
}

void KeyboardInjector::pressKeyCombo(std::vector<quint32> nativeKeys)
{
	std::vector<INPUT> inputs(nativeKeys.size() * 2);
	for (size_t i = 0; i < nativeKeys.size(); i++)
	{
		inputs[i].type = INPUT_KEYBOARD;
		addScanCode(inputs[i], nativeKeys[i]);
	}
	// Wait
	Sleep(PRESS_INTERVAL);
	for (size_t i = 0; i < nativeKeys.size(); i++)
	{
		inputs[i + nativeKeys.size()].type = INPUT_KEYBOARD;
		inputs[i + nativeKeys.size()].ki.dwFlags = KEYEVENTF_KEYUP;
		addScanCode(inputs[i + nativeKeys.size()], nativeKeys[i]);
	}
	sendInputs(static_cast<UINT>(nativeKeys.size() * 2), inputs.data());
}

void KeyboardInjector::keyDown(quint32 nativeScanCode)
{
	INPUT input = {};
	input.type = INPUT_KEYBOARD;
	addScanCode(input, nativeScanCode);
	sendInputs(1, &input);
}

void KeyboardInjector::keyUp(quint32 nativeScanCode)
{
	INPUT input = {};
	input.type = INPUT_KEYBOARD;
	input.ki.dwFlags = KEYEVENTF_KEYUP;
	addScanCode(input, nativeScanCode);
	sendInputs(1, &input);
}

void KeyboardInjector::keyComboUp(std::vector<quint32> nativeKeys)
{
	std::vector<INPUT> inputs(nativeKeys.size());
	for (size_t i = 0; i < nativeKeys.size(); i++)
	{
		inputs[i].type = INPUT_KEYBOARD;
		inputs[i].ki.dwFlags = KEYEVENTF_KEYUP;
		addScanCode(inputs[i], nativeKeys[i]);
	}
	sendInputs(static_cast<UINT>(nativeKeys.size()), inputs.data());
}

void KeyboardInjector::keyComboDown(std::vector<quint32> nativeKeys)
{
	std::vector<INPUT> inputs(nativeKeys.size());
	for (size_t i = 0; i < nativeKeys.size(); i++)
	{
		inputs[i].type = INPUT_KEYBOARD;
		addScanCode(inputs[i], nativeKeys[i]);
	}
	sendInputs(static_cast<UINT>(nativeKeys.size()), inputs.data());
}

void KeyboardInjector::typeUnicodeString(const QString &str)
{
	std::wstring wstr = str.toStdWString();
	std::vector<INPUT> inputs(wstr.size() * 2);
	for (size_t i = 0; i < wstr.size(); i++)
	{
		// Press the key using Unicode support
		inputs[2 * i].type = INPUT_KEYBOARD;
		inputs[2 * i].ki.wScan = static_cast<WORD>(wstr[i]);
		inputs[2 * i].ki.dwFlags = KEYEVENTF_UNICODE;
		// Release the key
		inputs[2 * i + 1].type = INPUT_KEYBOARD;
		inputs[2 * i + 1].ki.wScan = static_cast<WORD>(wstr[i]);
		inputs[2 * i + 1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
	}
	sendInputs(static_cast<UINT>(wstr.size() * 2), inputs.data());
}
