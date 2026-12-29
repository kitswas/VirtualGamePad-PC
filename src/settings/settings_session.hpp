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
	InvalidName,
	AlreadyExists,
	LastProfile,
	NotFound,
	UnsavedChanges,
	Failed
};

enum class CommitStatus
{
	Ok,
	Failed,
	RollbackFailed
};

struct CommitResult
{
	CommitStatus status = CommitStatus::Failed;
	QString backupDir; // set when RollbackFailed and backups retained
};

/**
 * @brief Editable settings and profile draft backed by files on commit().
 *
 * Loads all profiles eagerly. Unreadable original files and other files in the
 * profiles directory are preserved unchanged on commit unless edited. A successful
 * commit writes loaded profiles in the current schema. All edits stay in memory
 * until commit(). Cancel simply drops the session.
 */
class SettingsSession
{
  public:
	static constexpr const char *DEFAULT_PROFILE_NAME = "Default";
	static constexpr int DEFAULT_MOUSE_SENSITIVITY = 10;	   // ini units
	static constexpr int MOUSE_SENSITIVITY_MULTIPLIER = 10;	   // ini units per internal multiplier
	static constexpr int MOUSE_SENSITIVITY_SLIDER_SCALE = 100; // internal units per slider step
	static constexpr int MIN_MOUSE_SENSITIVITY_SLIDER = 1;
	static constexpr int MAX_MOUSE_SENSITIVITY_SLIDER = 18;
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
	const KeymapProfile &activeProfile() const;
	bool isActiveProfileDirty() const
	{
		return m_activeProfileDirty;
	}
	void setButtonBinding(GamepadButtons button, const InputBinding &binding);
	void setThumbstickInput(Thumbstick thumbstick, const ThumbstickInput &input);
	void setTriggerInput(Trigger trigger, const TriggerInput &input);

	QStringList availableProfiles() const;
	ProfileChangeResult switchProfile(const QString &profileName);
	ProfileChangeResult createProfile(const QString &profileName);
	ProfileChangeResult deleteProfile(const QString &profileName);
	void restoreDefaults();

	CommitResult commit();

	QString settingsFilePath() const
	{
		return m_settingsFilePath;
	}
	QString profilesDir() const
	{
		return m_profilesDir;
	}

	static int triggerThresholdPercent(float threshold);
	static float triggerThresholdFromPercent(double percent);

  private:
	QString m_settingsFilePath;
	QString m_profilesDir;
	int m_mouseSensitivity = DEFAULT_MOUSE_SENSITIVITY * MOUSE_SENSITIVITY_MULTIPLIER;
	quint16 m_port = DEFAULT_PORT_NUMBER;
	ExecutorType m_executorType = DEFAULT_EXECUTOR_TYPE;
	QString m_activeProfileName = DEFAULT_PROFILE_NAME;
	QMap<QString, KeymapProfile> m_profiles;
	QMap<QString, QString> m_preservedOriginalPaths;
	bool m_activeProfileDirty = false;

	KeymapProfile &mutableActiveProfile();
	void markActiveProfileEdited();
	bool isValidProfileName(const QString &profileName) const;
	void load();
};
