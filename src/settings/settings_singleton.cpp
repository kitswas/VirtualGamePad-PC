#include "settings_singleton.hpp"

#include "../appdir.hpp"

#include <QDir>

SettingsSingleton::SettingsSingleton()
	: m_session(QDir::toNativeSeparators(getConfigDir() + "/VirtualGamePad.ini"),
				getDataDir() + "/profiles")
{
}
