#pragma once

#include "settings_session.hpp"

#include <QString>

/**
 * @brief Runtime snapshot of committed settings.
 *
 * Preferences edits a separate SettingsSession and calls apply() after commit().
 */
class SettingsSingleton
{
  public:
	static SettingsSingleton &instance()
	{
		static SettingsSingleton _instance;
		return _instance;
	}

	int mouseSensitivity() const
	{
		return m_session.mouseSensitivity();
	}

	quint16 port() const
	{
		return m_session.port();
	}

	ExecutorType executorType() const
	{
		return m_session.executorType();
	}

	QString activeProfileName() const
	{
		return m_session.activeProfileName();
	}

	const KeymapProfile &activeKeymapProfile() const
	{
		return m_session.activeProfile();
	}

	void apply(const SettingsSession &session)
	{
		m_session = session;
	}

	QString settingsFilePath() const
	{
		return m_session.settingsFilePath();
	}

	QString profilesDir() const
	{
		return m_session.profilesDir();
	}

  private:
	SettingsSingleton();
	~SettingsSingleton() = default;
	SettingsSingleton(const SettingsSingleton &) = delete;
	SettingsSingleton &operator=(const SettingsSingleton &) = delete;

	SettingsSession m_session;
};
