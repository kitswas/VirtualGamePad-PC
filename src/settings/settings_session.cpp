#include "settings_session.hpp"

#include "settings.hpp"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QSaveFile>
#include <QSettings>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace
{
const QString PROFILES_DIR_NAME = QStringLiteral("profiles");
const QString BACKUPS_DIR_NAME = QStringLiteral("backups");
const QString SETTINGS_FILE_NAME = QStringLiteral("settings.ini");
const QString PROFILE_FILE_SUFFIX = QStringLiteral(".ini");
const QString PROFILE_FILE_FILTER = QStringLiteral("*.ini");
const QString STAGING_DIR_SUFFIX = QStringLiteral(".staging-XXXXXX");
const QString BACKUP_FILE_NAME_TEMPLATE = QStringLiteral("backup-%1");

QString profileFilePath(const QDir &profilesDir, const QString &profileName)
{
	return profilesDir.filePath(profileName + PROFILE_FILE_SUFFIX);
}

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

struct BackupEntry
{
	QString targetPath;
	QString backupPath;
};

class CommitGuard
{
  public:
	explicit CommitGuard(const QString &backupDirPath) : m_backupDir(backupDirPath)
	{
	}

	~CommitGuard()
	{
		if (!m_committed && !rollback())
			qCritical() << "Rollback failed; target files may be in an inconsistent state";
		removeBackups();
	}

	CommitGuard(const CommitGuard &) = delete;
	CommitGuard &operator=(const CommitGuard &) = delete;

	bool backup(const QString &targetPath)
	{
		if (!QFile::exists(targetPath) || findBackup(targetPath))
			return true;
		const QString backupPath = m_backupDir.filePath(BACKUP_FILE_NAME_TEMPLATE.arg(m_backups.size()));
		if (!QFile::copy(targetPath, backupPath))
		{
			qWarning() << "Failed to back up file:" << targetPath;
			return false;
		}
		m_backups.append({targetPath, backupPath});
		return true;
	}

	void markPlaced(const QString &targetPath)
	{
		m_placed.append(targetPath);
	}

	void markRemoved(const QString &targetPath)
	{
		m_removed.append(targetPath);
	}

	void commit()
	{
		m_committed = true;
	}

  private:
	const BackupEntry *findBackup(const QString &targetPath) const
	{
		for (const BackupEntry &entry : m_backups)
		{
			if (entry.targetPath == targetPath)
				return &entry;
		}
		return nullptr;
	}

	bool restorePlaced(const QString &targetPath)
	{
		const BackupEntry *backup = findBackup(targetPath);
		if (!backup)
		{
			if (QFile::exists(targetPath) && !QFile::remove(targetPath))
			{
				qWarning() << "Failed to remove placed file during rollback:" << targetPath;
				return false;
			}
			return true;
		}
		if (!replaceFile(backup->backupPath, targetPath))
		{
			qWarning() << "Failed to restore backup for:" << targetPath;
			return false;
		}
		return true;
	}

	bool rollback()
	{
		bool ok = true;
		for (const QString &targetPath : std::as_const(m_placed))
		{
			if (!restorePlaced(targetPath))
				ok = false;
		}
		for (const QString &targetPath : std::as_const(m_removed))
		{
			const BackupEntry *backup = findBackup(targetPath);
			if (backup && !replaceFile(backup->backupPath, targetPath))
			{
				qWarning() << "Failed to restore backup for:" << targetPath;
				ok = false;
			}
		}
		return ok;
	}

	void removeBackups()
	{
		for (const BackupEntry &entry : std::as_const(m_backups))
		{
			if (!QFile::remove(entry.backupPath) && QFile::exists(entry.backupPath))
				qWarning() << "Failed to remove backup file:" << entry.backupPath;
		}
	}

	QDir m_backupDir;
	QList<BackupEntry> m_backups;
	QStringList m_placed;
	QStringList m_removed;
	bool m_committed = false;
};

QString stagingDirectoryTemplate(const QDir &profilesParent, const QFileInfo &profilesDirInfo)
{
	QString stagingPrefix = profilesDirInfo.fileName();
	if (stagingPrefix.isEmpty())
		stagingPrefix = PROFILES_DIR_NAME;
	return profilesParent.filePath(stagingPrefix + STAGING_DIR_SUFFIX);
}

bool prepareStagingDirectories(QDir &stagingRoot)
{
	if (!stagingRoot.mkpath(PROFILES_DIR_NAME) || !stagingRoot.mkpath(BACKUPS_DIR_NAME))
	{
		qWarning() << "Failed to prepare staging directories:" << stagingRoot.path();
		return false;
	}
	return true;
}

bool stageProfiles(const QMap<QString, KeymapProfile> &profiles,
				   const QDir &stagedProfilesDir,
				   QMap<QString, QString> &stagedProfilePaths)
{
	for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it)
	{
		const QString stagedPath = stagedProfilesDir.filePath(it.key() + PROFILE_FILE_SUFFIX);
		if (!it.value().save(stagedPath))
		{
			qWarning() << "Failed to stage profile:" << it.key();
			return false;
		}
		stagedProfilePaths.insert(it.key(), stagedPath);
	}
	return true;
}

bool stageSettings(const QString &stagedSettingsPath,
				   const QString &settingsFilePath,
				   int sensitivity,
				   quint16 port,
				   ExecutorType executorType,
				   const QString &activeProfileName)
{
	QSettings settings(stagedSettingsPath, QSettings::IniFormat);
	if (settings.status() != QSettings::NoError)
	{
		qWarning() << "Failed to stage settings file:" << settingsFilePath;
		return false;
	}
	settings.setValue(setting_keys::mouse_sensitivity, sensitivity);
	settings.setValue(setting_keys::server_port, port);
	settings.setValue(setting_keys::executor_type, static_cast<int>(executorType));
	settings.setValue(setting_keys::profiles_active, activeProfileName);
	settings.sync();
	if (settings.status() != QSettings::NoError)
	{
		qWarning() << "Failed to stage settings file:" << settingsFilePath;
		return false;
	}
	return true;
}

bool backupTargets(CommitGuard &guard,
				   const QDir &profilesDir,
				   const QMap<QString, KeymapProfile> &profiles,
				   const QStringList &deletedProfiles,
				   const QString &settingsFilePath)
{
	for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it)
	{
		if (!guard.backup(profileFilePath(profilesDir, it.key())))
			return false;
	}
	for (const QString &name : deletedProfiles)
	{
		if (!guard.backup(profileFilePath(profilesDir, name)))
			return false;
	}
	return guard.backup(settingsFilePath);
}

bool applyStagedFiles(CommitGuard &guard,
					  const QDir &profilesDir,
					  const QMap<QString, QString> &stagedProfilePaths,
					  const QString &stagedSettingsPath,
					  const QString &settingsFilePath)
{
	for (auto it = stagedProfilePaths.constBegin(); it != stagedProfilePaths.constEnd(); ++it)
	{
		const QString target = profileFilePath(profilesDir, it.key());
		if (!replaceFile(it.value(), target))
		{
			qWarning() << "Failed to replace profile:" << target;
			return false;
		}
		guard.markPlaced(target);
	}
	if (!replaceFile(stagedSettingsPath, settingsFilePath))
	{
		qWarning() << "Failed to replace settings file:" << settingsFilePath;
		return false;
	}
	guard.markPlaced(settingsFilePath);
	return true;
}

bool removeDeletedProfiles(CommitGuard &guard, const QDir &profilesDir, const QStringList &deletedProfiles)
{
	for (const QString &name : deletedProfiles)
	{
		const QString path = profileFilePath(profilesDir, name);
		if (!QFile::exists(path))
			continue;
		if (!QFile::remove(path))
		{
			qWarning() << "Failed to delete profile:" << path;
			return false;
		}
		guard.markRemoved(path);
	}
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
	return profileFilePath(QDir(m_profilesDir), profileName);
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
	const auto it = m_profiles.constFind(m_activeProfileName);
	Q_ASSERT(it != m_profiles.constEnd());
	return it.value();
}

KeymapProfile &SettingsSession::activeProfile()
{
	auto it = m_profiles.find(m_activeProfileName);
	Q_ASSERT(it != m_profiles.end());
	return it.value();
}

QStringList SettingsSession::availableProfiles() const
{
	QStringList profiles;
	QDir dir(m_profilesDir);
	if (dir.exists())
	{
		const QFileInfoList files =
			dir.entryInfoList(QStringList{PROFILE_FILE_FILTER}, QDir::Files, QDir::Name);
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

	m_deletedProfiles.removeAll(profileName);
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
	QDir profilesDir(m_profilesDir);
	const QFileInfo profilesDirInfo(QDir::cleanPath(profilesDir.absolutePath()));
	QDir profilesParent = profilesDirInfo.dir();
	if (!profilesParent.exists() && !profilesParent.mkpath("."))
	{
		qWarning() << "Failed to create profiles directory parent:" << profilesParent.absolutePath();
		return false;
	}

	QTemporaryDir stagingDir(stagingDirectoryTemplate(profilesParent, profilesDirInfo));
	if (!stagingDir.isValid())
	{
		qWarning() << "Failed to create staging directory for profiles:" << m_profilesDir;
		return false;
	}

	QDir stagingRoot(stagingDir.path());
	if (!prepareStagingDirectories(stagingRoot))
		return false;

	const QDir stagedProfilesDir(stagingRoot.filePath(PROFILES_DIR_NAME));
	QMap<QString, QString> stagedProfilePaths;
	if (!stageProfiles(m_profiles, stagedProfilesDir, stagedProfilePaths))
		return false;

	const QString stagedSettingsPath = stagingRoot.filePath(SETTINGS_FILE_NAME);
	if (!stageSettings(stagedSettingsPath,
					   m_settingsFilePath,
					   m_mouseSensitivity / MOUSE_SENSITIVITY_MULTIPLIER,
					   m_port,
					   m_executorType,
					   m_activeProfileName))
		return false;

	CommitGuard guard(stagingRoot.filePath(BACKUPS_DIR_NAME));
	if (!backupTargets(guard, profilesDir, m_profiles, m_deletedProfiles, m_settingsFilePath))
		return false;

	if (!profilesDir.exists() && !profilesDir.mkpath("."))
	{
		qWarning() << "Failed to create profiles directory:" << m_profilesDir;
		return false;
	}

	if (!applyStagedFiles(guard, profilesDir, stagedProfilePaths, stagedSettingsPath, m_settingsFilePath))
		return false;
	if (!removeDeletedProfiles(guard, profilesDir, m_deletedProfiles))
		return false;

	guard.commit();
	m_deletedProfiles.clear();
	return true;
}
