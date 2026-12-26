#pragma once

#include "keymap_profile.hpp"

#include <QMap>
#include <QString>
#include <QStringList>

enum class ExecutorType
{
	GamepadExecutor,
	KeyboardMouseExecutor
};

enum class ProfileChangeResult
{
	Ok,
	EmptyName,
	AlreadyExists,
	ActiveProfile,
	NotFound,
	Failed
};

/**
 * @brief Editable settings and profile draft backed by files on commit().
 *
 * All edits stay in memory until commit(). Cancel simply drops the session.
 */
class SettingsSession
{
  public:
	static constexpr const char *DEFAULT_PROFILE_NAME = "Default";
	static constexpr int DEFAULT_MOUSE_SENSITIVITY = 10;
	static constexpr int MOUSE_SENSITIVITY_MULTIPLIER = 10;
	static constexpr int MOUSE_SENSITIVITY_SLIDER_SCALE = 100; // internal units per slider step
	static constexpr quint16 DEFAULT_PORT_NUMBER = 0;
	static constexpr ExecutorType DEFAULT_EXECUTOR_TYPE = ExecutorType::KeyboardMouseExecutor;

	SettingsSession(const QString &settingsFilePath, const QString &profilesDir);

	int mouseSensitivity() const
	{
		return m_mouseSensitivity;
	}
	int mouseSensitivitySlider() const;
	void setMouseSensitivitySlider(int sliderValue);

	quint16 port() const
	{
		return m_port;
	}
	void setPort(quint16 port)
	{
		m_port = port;
	}

	ExecutorType executorType() const
	{
		return m_executorType;
	}
	void setExecutorType(ExecutorType type)
	{
		m_executorType = type;
	}

	QString activeProfileName() const
	{
		return m_activeProfileName;
	}
	const KeymapProfile &activeProfile() const
	{
		return m_profile;
	}
	KeymapProfile &activeProfile()
	{
		return m_profile;
	}

	QStringList availableProfiles() const;
	ProfileChangeResult switchProfile(const QString &profileName);
	ProfileChangeResult createProfile(const QString &profileName);
	ProfileChangeResult deleteProfile(const QString &profileName);
	void restoreDefaults();

	bool commit();

	QString settingsFilePath() const
	{
		return m_settingsFilePath;
	}
	QString profilesDir() const
	{
		return m_profilesDir;
	}

  private:
	QString m_settingsFilePath;
	QString m_profilesDir;
	int m_mouseSensitivity = DEFAULT_MOUSE_SENSITIVITY * MOUSE_SENSITIVITY_MULTIPLIER;
	quint16 m_port = DEFAULT_PORT_NUMBER;
	ExecutorType m_executorType = DEFAULT_EXECUTOR_TYPE;
	QString m_activeProfileName = DEFAULT_PROFILE_NAME;
	KeymapProfile m_profile;
	QMap<QString, KeymapProfile> m_newProfiles;
	QStringList m_deletedProfiles;

	QString profilePath(const QString &profileName) const;
	void load();
};
