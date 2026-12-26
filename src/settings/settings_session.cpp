#include "settings_session.hpp"

#include "settings.hpp"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>

namespace
{
ExecutorType parseExecutorType(int value, ExecutorType fallback)
{
	switch (value)
	{
	case static_cast<int>(ExecutorType::GamepadExecutor):
		return ExecutorType::GamepadExecutor;
	case static_cast<int>(ExecutorType::KeyboardMouseExecutor):
		return ExecutorType::KeyboardMouseExecutor;
	default:
		qWarning() << "Unknown executor type in settings:" << value << "- using default";
		return fallback;
	}
}
} // namespace

SettingsSession::SettingsSession(const QString &settingsFilePath, const QString &profilesDir)
	: m_settingsFilePath(settingsFilePath), m_profilesDir(profilesDir)
{
	load();
}

QString SettingsSession::profilePath(const QString &profileName) const
{
	return QDir(m_profilesDir).filePath(profileName + ".ini");
}

void SettingsSession::load()
{
	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	qInfo() << "Settings file path:" << settings.fileName();

	m_mouseSensitivity = MOUSE_SENSITIVITY_MULTIPLIER *
						 settings.value(setting_keys::mouse_sensitivity, DEFAULT_MOUSE_SENSITIVITY).toInt();
	m_port = static_cast<quint16>(settings.value(setting_keys::server_port, DEFAULT_PORT_NUMBER).toUInt());
	const int savedExecutorType =
		settings.value(setting_keys::executor_type, static_cast<int>(DEFAULT_EXECUTOR_TYPE)).toInt();
	m_executorType = parseExecutorType(savedExecutorType, DEFAULT_EXECUTOR_TYPE);

	m_activeProfileName = settings.value(setting_keys::profiles_active, DEFAULT_PROFILE_NAME).toString();
	if (m_activeProfileName.isEmpty())
		m_activeProfileName = DEFAULT_PROFILE_NAME;

	const QString path = profilePath(m_activeProfileName);
	if (!m_profile.load(path))
		qInfo() << "Using default mappings for active profile:" << m_activeProfileName;
}

int SettingsSession::mouseSensitivitySlider() const
{
	return m_mouseSensitivity / MOUSE_SENSITIVITY_SLIDER_SCALE;
}

void SettingsSession::setMouseSensitivitySlider(int sliderValue)
{
	m_mouseSensitivity = sliderValue * MOUSE_SENSITIVITY_SLIDER_SCALE;
}

QStringList SettingsSession::availableProfiles() const
{
	QStringList profiles;
	QDir dir(m_profilesDir);
	if (dir.exists())
	{
		const QFileInfoList files = dir.entryInfoList(QStringList{"*.ini"}, QDir::Files, QDir::Name);
		for (const QFileInfo &file : files)
		{
			const QString name = file.baseName();
			if (!m_deletedProfiles.contains(name))
				profiles.append(name);
		}
	}

	for (auto it = m_newProfiles.constBegin(); it != m_newProfiles.constEnd(); ++it)
	{
		if (!profiles.contains(it.key()))
			profiles.append(it.key());
	}

	profiles.removeDuplicates();
	profiles.sort();
	if (profiles.isEmpty())
		profiles.append(DEFAULT_PROFILE_NAME);
	return profiles;
}

ProfileChangeResult SettingsSession::switchProfile(const QString &profileName)
{
	if (profileName.isEmpty())
		return ProfileChangeResult::EmptyName;
	if (profileName == m_activeProfileName)
		return ProfileChangeResult::Ok;

	if (m_newProfiles.contains(m_activeProfileName))
		m_newProfiles.insert(m_activeProfileName, m_profile);

	if (m_newProfiles.contains(profileName))
	{
		m_profile = m_newProfiles.value(profileName);
		m_activeProfileName = profileName;
		return ProfileChangeResult::Ok;
	}

	if (m_deletedProfiles.contains(profileName))
		return ProfileChangeResult::NotFound;

	const QString path = profilePath(profileName);
	if (QFile::exists(path))
	{
		KeymapProfile candidate;
		if (!candidate.load(path))
			return ProfileChangeResult::Failed;
		m_profile = candidate;
	}
	else
	{
		m_profile.resetToDefaults();
	}
	m_activeProfileName = profileName;
	return ProfileChangeResult::Ok;
}

ProfileChangeResult SettingsSession::createProfile(const QString &profileName)
{
	if (profileName.isEmpty())
		return ProfileChangeResult::EmptyName;
	if (availableProfiles().contains(profileName))
		return ProfileChangeResult::AlreadyExists;

	m_newProfiles.insert(profileName, m_profile);
	m_activeProfileName = profileName;
	return ProfileChangeResult::Ok;
}

ProfileChangeResult SettingsSession::deleteProfile(const QString &profileName)
{
	if (profileName.isEmpty())
		return ProfileChangeResult::EmptyName;
	if (profileName == m_activeProfileName)
		return ProfileChangeResult::ActiveProfile;
	if (m_newProfiles.remove(profileName) > 0)
		return ProfileChangeResult::Ok;
	if (m_deletedProfiles.contains(profileName) || !QFile::exists(profilePath(profileName)))
		return ProfileChangeResult::NotFound;

	m_deletedProfiles.append(profileName);
	return ProfileChangeResult::Ok;
}

void SettingsSession::restoreDefaults()
{
	m_mouseSensitivity = DEFAULT_MOUSE_SENSITIVITY * MOUSE_SENSITIVITY_MULTIPLIER;
	m_port = DEFAULT_PORT_NUMBER;
	m_executorType = DEFAULT_EXECUTOR_TYPE;
	m_profile.resetToDefaults();
}

bool SettingsSession::commit()
{
	QDir dir(m_profilesDir);
	if (!dir.exists() && !dir.mkpath("."))
	{
		qWarning() << "Failed to create profiles directory:" << m_profilesDir;
		return false;
	}

	for (const QString &name : m_deletedProfiles)
	{
		const QString path = profilePath(name);
		if (QFile::exists(path) && !QFile::remove(path))
		{
			qWarning() << "Failed to delete profile:" << path;
			return false;
		}
	}

	for (auto it = m_newProfiles.constBegin(); it != m_newProfiles.constEnd(); ++it)
	{
		if (it.key() == m_activeProfileName)
			continue;
		if (!it.value().save(profilePath(it.key())))
			return false;
	}

	if (!m_profile.save(profilePath(m_activeProfileName)))
		return false;

	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	if (settings.status() != QSettings::NoError)
	{
		qWarning() << "Failed to open settings file for saving:" << m_settingsFilePath;
		return false;
	}
	settings.setValue(setting_keys::mouse_sensitivity, m_mouseSensitivity / MOUSE_SENSITIVITY_MULTIPLIER);
	settings.setValue(setting_keys::server_port, m_port);
	settings.setValue(setting_keys::executor_type, static_cast<int>(m_executorType));
	settings.setValue(setting_keys::profiles_active, m_activeProfileName);
	settings.sync();
	if (settings.status() != QSettings::NoError)
	{
		qWarning() << "Failed to save settings file:" << m_settingsFilePath;
		return false;
	}

	m_newProfiles.clear();
	m_deletedProfiles.clear();
	return true;
}
