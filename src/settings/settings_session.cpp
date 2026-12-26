#include "settings_session.hpp"

#include "settings.hpp"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <algorithm>
#include <cmath>
#include <limits>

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

bool replaceFile(const QString &stagedPath, const QString &targetPath)
{
	QFile staged(stagedPath);
	if (!staged.open(QIODevice::ReadOnly))
		return false;
	QSaveFile target(targetPath);
	if (!target.open(QIODevice::WriteOnly))
		return false;
	while (!staged.atEnd())
	{
		const QByteArray chunk = staged.read(1 << 20);
		if (chunk.isEmpty() && !staged.atEnd())
		{
			target.cancelWriting();
			return false;
		}
		if (target.write(chunk) != chunk.size())
		{
			target.cancelWriting();
			return false;
		}
	}
	if (!target.commit())
		return false;
	QFile::remove(stagedPath);
	return true;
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

bool SettingsSession::isValidProfileName(const QString &profileName) const
{
	if (profileName.isEmpty() || profileName != profileName.trimmed())
		return false;
	if (profileName == "." || profileName == "..")
		return false;
	if (profileName.endsWith('.') || profileName.endsWith(' '))
		return false;
	for (const QChar ch : profileName)
	{
		if (ch.unicode() < 0x20 || QStringView(u"<>:\"/\\|?*").contains(ch))
			return false;
	}
	return true;
}

void SettingsSession::load()
{
	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	qInfo() << "Settings file path:" << settings.fileName();

	bool ok = false;
	const int savedSensitivity =
		settings.value(setting_keys::mouse_sensitivity, DEFAULT_MOUSE_SENSITIVITY).toInt(&ok);
	const int sliderDivisor = MOUSE_SENSITIVITY_SLIDER_SCALE / MOUSE_SENSITIVITY_MULTIPLIER;
	const int savedSlider =
		ok && savedSensitivity > 0 ? savedSensitivity / sliderDivisor : MIN_MOUSE_SENSITIVITY_SLIDER;
	const int slider = std::clamp(savedSlider, MIN_MOUSE_SENSITIVITY_SLIDER, MAX_MOUSE_SENSITIVITY_SLIDER);
	m_mouseSensitivity = slider * MOUSE_SENSITIVITY_SLIDER_SCALE;

	const uint savedPort = settings.value(setting_keys::server_port, DEFAULT_PORT_NUMBER).toUInt(&ok);
	m_port = ok && savedPort <= std::numeric_limits<quint16>::max() ? static_cast<quint16>(savedPort)
																	: DEFAULT_PORT_NUMBER;
	if (!ok || savedPort > std::numeric_limits<quint16>::max())
		qWarning() << "Invalid server port in settings; using default";

	const int savedExecutorType =
		settings.value(setting_keys::executor_type, static_cast<int>(DEFAULT_EXECUTOR_TYPE)).toInt();
	m_executorType = parseExecutorType(savedExecutorType, DEFAULT_EXECUTOR_TYPE);

	QString savedProfile = settings.value(setting_keys::profiles_active, DEFAULT_PROFILE_NAME).toString();
	if (!isValidProfileName(savedProfile))
	{
		qWarning() << "Invalid active profile name in settings; using default:" << savedProfile;
		savedProfile = DEFAULT_PROFILE_NAME;
	}
	m_activeProfileName = savedProfile;

	KeymapProfile profile;
	if (!profile.load(profilePath(m_activeProfileName)))
		qInfo() << "Using default mappings for active profile:" << m_activeProfileName;
	m_profiles.insert(m_activeProfileName, profile);
}

int SettingsSession::mouseSensitivitySlider() const
{
	return std::clamp(m_mouseSensitivity / MOUSE_SENSITIVITY_SLIDER_SCALE,
					  MIN_MOUSE_SENSITIVITY_SLIDER,
					  MAX_MOUSE_SENSITIVITY_SLIDER);
}

void SettingsSession::setMouseSensitivitySlider(int sliderValue)
{
	m_mouseSensitivity =
		std::clamp(sliderValue, MIN_MOUSE_SENSITIVITY_SLIDER, MAX_MOUSE_SENSITIVITY_SLIDER) *
		MOUSE_SENSITIVITY_SLIDER_SCALE;
}

const KeymapProfile &SettingsSession::activeProfile() const
{
	static const KeymapProfile empty;
	auto it = m_profiles.constFind(m_activeProfileName);
	return it != m_profiles.constEnd() ? it.value() : empty;
}

KeymapProfile &SettingsSession::activeProfile()
{
	return m_profiles[m_activeProfileName];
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
			if (isValidProfileName(name) && !m_deletedProfiles.contains(name))
				profiles.append(name);
		}
	}

	for (auto it = m_profiles.constBegin(); it != m_profiles.constEnd(); ++it)
	{
		if (isValidProfileName(it.key()) && !m_deletedProfiles.contains(it.key()) &&
			!profiles.contains(it.key()))
			profiles.append(it.key());
	}
	if (!m_activeProfileName.isEmpty() && !m_deletedProfiles.contains(m_activeProfileName) &&
		!profiles.contains(m_activeProfileName))
		profiles.append(m_activeProfileName);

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
	if (!isValidProfileName(profileName))
		return ProfileChangeResult::InvalidName;
	if (profileName == m_activeProfileName)
		return ProfileChangeResult::Ok;
	if (m_deletedProfiles.contains(profileName))
		return ProfileChangeResult::NotFound;

	if (!m_profiles.contains(profileName))
	{
		KeymapProfile profile;
		const QString path = profilePath(profileName);
		if (QFile::exists(path))
		{
			if (!profile.load(path))
				return ProfileChangeResult::Failed;
		}
		else
		{
			profile.resetToDefaults();
		}
		m_profiles.insert(profileName, profile);
	}
	m_activeProfileName = profileName;
	return ProfileChangeResult::Ok;
}

ProfileChangeResult SettingsSession::createProfile(const QString &profileName)
{
	if (profileName.isEmpty())
		return ProfileChangeResult::EmptyName;
	if (!isValidProfileName(profileName))
		return ProfileChangeResult::InvalidName;
	if (availableProfiles().contains(profileName))
		return ProfileChangeResult::AlreadyExists;

	m_profiles.insert(profileName, activeProfile());
	m_activeProfileName = profileName;
	return ProfileChangeResult::Ok;
}

ProfileChangeResult SettingsSession::deleteProfile(const QString &profileName)
{
	if (profileName.isEmpty())
		return ProfileChangeResult::EmptyName;
	if (!isValidProfileName(profileName))
		return ProfileChangeResult::InvalidName;

	QStringList remaining = availableProfiles();
	if (!remaining.contains(profileName))
		return ProfileChangeResult::NotFound;
	remaining.removeAll(profileName);
	if (remaining.isEmpty())
		return ProfileChangeResult::LastProfile;

	if (profileName == m_activeProfileName)
	{
		if (switchProfile(remaining.first()) != ProfileChangeResult::Ok)
			return ProfileChangeResult::Failed;
	}

	m_profiles.remove(profileName);
	if (QFile::exists(profilePath(profileName)) && !m_deletedProfiles.contains(profileName))
		m_deletedProfiles.append(profileName);
	return ProfileChangeResult::Ok;
}

void SettingsSession::restoreDefaults()
{
	m_mouseSensitivity = DEFAULT_MOUSE_SENSITIVITY * MOUSE_SENSITIVITY_MULTIPLIER;
	m_port = DEFAULT_PORT_NUMBER;
	m_executorType = DEFAULT_EXECUTOR_TYPE;
	activeProfile().resetToDefaults();
}

int SettingsSession::triggerThresholdPercent(float threshold)
{
	if (!std::isfinite(threshold))
		return 50;
	const float clamped = std::clamp(threshold, 0.0f, 1.0f);
	return static_cast<int>(std::lround(clamped * 100.0f));
}

float SettingsSession::triggerThresholdFromPercent(double percent)
{
	if (!std::isfinite(percent))
		return 0.5f;
	return static_cast<float>(std::clamp(percent, 0.0, 100.0)) / 100.0f;
}

bool SettingsSession::commit()
{
	QDir dir(m_profilesDir);
	if (!dir.exists() && !dir.mkpath("."))
	{
		qWarning() << "Failed to create profiles directory:" << m_profilesDir;
		return false;
	}

	QMap<QString, QString> stagedProfiles;
	QString stagedSettings = m_settingsFilePath + ".new";

	auto removeStagedFiles = [&stagedProfiles, &stagedSettings]()
	{
		for (auto it = stagedProfiles.constBegin(); it != stagedProfiles.constEnd(); ++it)
			QFile::remove(it.value());
		QFile::remove(stagedSettings);
	};

	for (auto it = m_profiles.constBegin(); it != m_profiles.constEnd(); ++it)
	{
		const QString tempPath = profilePath(it.key()) + ".new";
		QFile::remove(tempPath);
		if (!it.value().save(tempPath))
		{
			stagedProfiles.insert(it.key(), tempPath);
			removeStagedFiles();
			return false;
		}
		stagedProfiles.insert(it.key(), tempPath);
	}

	QFile::remove(stagedSettings);
	{
		QSettings settings(stagedSettings, QSettings::IniFormat);
		if (settings.status() != QSettings::NoError)
		{
			removeStagedFiles();
			return false;
		}
		settings.setValue(setting_keys::mouse_sensitivity,
						  m_mouseSensitivity / MOUSE_SENSITIVITY_MULTIPLIER);
		settings.setValue(setting_keys::server_port, m_port);
		settings.setValue(setting_keys::executor_type, static_cast<int>(m_executorType));
		settings.setValue(setting_keys::profiles_active, m_activeProfileName);
		settings.sync();
		if (settings.status() != QSettings::NoError)
		{
			qWarning() << "Failed to stage settings file:" << m_settingsFilePath;
			removeStagedFiles();
			return false;
		}
	}

	for (const QString &name : m_deletedProfiles)
	{
		const QString path = profilePath(name);
		if (QFile::exists(path) && !QFile::remove(path))
		{
			qWarning() << "Failed to delete profile:" << path;
			removeStagedFiles();
			return false;
		}
	}

	for (auto it = stagedProfiles.constBegin(); it != stagedProfiles.constEnd(); ++it)
	{
		const QString target = profilePath(it.key());
		if (!replaceFile(it.value(), target))
		{
			qWarning() << "Failed to replace profile:" << target;
			removeStagedFiles();
			return false;
		}
	}

	if (!replaceFile(stagedSettings, m_settingsFilePath))
	{
		qWarning() << "Failed to replace settings file:" << m_settingsFilePath;
		removeStagedFiles();
		return false;
	}

	m_deletedProfiles.clear();
	return true;
}
