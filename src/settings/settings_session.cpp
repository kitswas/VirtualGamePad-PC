#include "settings_session.hpp"

#include "settings.hpp"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QSaveFile>
#include <QSettings>
#include <QStringView>
#include <QTemporaryDir>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>
#include <vector>

namespace
{
const QString PROFILES_DIR_NAME = QStringLiteral("profiles");
const QString NEW_PROFILES_DIR_NAME = QStringLiteral("new-profiles");
const QString OLD_PROFILES_DIR_NAME = QStringLiteral("old-profiles");
const QString SETTINGS_FILE_NAME = QStringLiteral("settings.ini");
const QString OLD_SETTINGS_FILE_NAME = QStringLiteral("old-settings.ini");
const QString PROFILE_FILE_SUFFIX = QStringLiteral(".ini");
const QString PROFILE_FILE_FILTER = QStringLiteral("*.ini");
const QString STAGING_DIR_SUFFIX = QStringLiteral(".staging-XXXXXX");
constexpr int kTriggerThresholdPercentScale = 100;

QString profileFilePath(const QDir &profilesDir, const QString &profileName)
{
	return profilesDir.filePath(profileName + PROFILE_FILE_SUFFIX);
}

bool isReservedDeviceName(const QString &profileName)
{
	static constexpr auto kReservedNames = std::to_array<QStringView>(
		{u"CON",  u"PRN",  u"AUX",	u"NUL",	 u"COM1", u"COM2", u"COM3",	  u"COM4",
		 u"COM5", u"COM6", u"COM7", u"COM8", u"COM9", u"LPT1", u"LPT2",	  u"LPT3",
		 u"LPT4", u"LPT5", u"LPT6", u"LPT7", u"LPT8", u"LPT9", u"CONIN$", u"CONOUT$"});
	const qsizetype dot = profileName.indexOf(u'.');
	const QStringView base = QStringView(profileName).left(dot < 0 ? profileName.size() : dot);
	return std::ranges::any_of(kReservedNames,
							   [&](QStringView reserved)
							   {
								   return base.compare(reserved, Qt::CaseInsensitive) == 0;
							   });
}

QString existingProfileKey(const QMap<QString, KeymapProfile> &profiles, const QString &profileName)
{
#ifdef Q_OS_WIN
	for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it)
	{
		if (it.key().compare(profileName, Qt::CaseInsensitive) == 0)
			return it.key();
	}
	return {};
#else
	return profiles.contains(profileName) ? profileName : QString{};
#endif
}

ExecutorType parseExecutorType(int value, ExecutorType fallback)
{
	using enum ExecutorType;
	switch (value)
	{
	case static_cast<int>(GamepadExecutor):
		return GamepadExecutor;
	case static_cast<int>(KeyboardMouseExecutor):
		return KeyboardMouseExecutor;
	default:
		qWarning() << "Unknown executor type in settings:" << value << "- using default";
		return fallback;
	}
}

bool replaceFile(const QString &stagedPath, const QString &targetPath, bool removeSource = true)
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
	if (removeSource)
		QFile::remove(stagedPath);
	return true;
}

QString stagingDirectoryTemplate(const QDir &profilesParent, const QFileInfo &profilesDirInfo)
{
	QString stagingPrefix = profilesDirInfo.fileName();
	if (stagingPrefix.isEmpty())
		stagingPrefix = PROFILES_DIR_NAME;
	return profilesParent.filePath(stagingPrefix + STAGING_DIR_SUFFIX);
}

bool stageProfiles(const QMap<QString, KeymapProfile> &profiles,
				   const QMap<QString, QString> &preservedOriginalPaths,
				   const QDir &stagedProfilesDir)
{
	for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it)
	{
		if (preservedOriginalPaths.contains(it.key()))
			continue;
		const QString stagedPath = profileFilePath(stagedProfilesDir, it.key());
		if (!it.value().save(stagedPath))
		{
			qWarning() << "Failed to stage profile:" << it.key();
			return false;
		}
	}
	return true;
}

bool hasProfileSuffix(const QString &fileName)
{
#ifdef Q_OS_WIN
	return fileName.endsWith(PROFILE_FILE_SUFFIX, Qt::CaseInsensitive);
#else
	return fileName.endsWith(PROFILE_FILE_SUFFIX, Qt::CaseSensitive);
#endif
}

bool carryOverUnmanagedEntries(const QString &oldProfilesPath,
							   const QDir &newProfilesDir,
							   const QMap<QString, KeymapProfile> &profiles,
							   const QMap<QString, QString> &preservedOriginalPaths,
							   std::vector<std::pair<QString, QString>> &movedEntries)
{
	const QFileInfoList entries =
		QDir(oldProfilesPath)
			.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
						   QDir::Name);
	for (const QFileInfo &entry : entries)
	{
		const QString fileName = entry.fileName();
		if (entry.isFile() && hasProfileSuffix(fileName))
		{
			const QString stem = entry.completeBaseName();
			if (profiles.contains(stem) && !preservedOriginalPaths.contains(stem))
				continue;
		}
		const QString sourcePath = entry.absoluteFilePath();
		const QString targetPath = newProfilesDir.filePath(fileName);
		if (!QDir().rename(sourcePath, targetPath))
		{
			qWarning() << "Failed to preserve profile directory entry:" << sourcePath;
			return false;
		}
		movedEntries.emplace_back(sourcePath, targetPath);
	}
	return true;
}

bool restoreMovedEntries(std::vector<std::pair<QString, QString>> &movedEntries)
{
	bool ok = true;
	for (auto it = movedEntries.rbegin(); it != movedEntries.rend(); ++it)
	{
		if (!QDir().rename(it->second, it->first))
		{
			qWarning() << "Failed to restore profile directory entry:" << it->first;
			ok = false;
		}
	}
	movedEntries.clear();
	return ok;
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

bool rollbackCommit(const QString &liveProfilesPath,
					const QString &oldProfilesPath,
					bool oldProfilesMoved,
					const QString &settingsFilePath,
					const QString &oldSettingsPath,
					bool settingsExisted)
{
	bool ok = true;
	if (oldProfilesMoved && !QDir().rename(oldProfilesPath, liveProfilesPath))
	{
		qWarning() << "Failed to restore profiles directory during rollback:" << liveProfilesPath;
		ok = false;
	}
	if (settingsExisted)
	{
		if (!replaceFile(oldSettingsPath, settingsFilePath, false))
		{
			qWarning() << "Failed to restore settings file during rollback:" << settingsFilePath;
			ok = false;
		}
	}
	else if (QFile::exists(settingsFilePath) && !QFile::remove(settingsFilePath))
	{
		qWarning() << "Failed to remove newly written settings file during rollback:" << settingsFilePath;
		ok = false;
	}
	return ok;
}
} // namespace

SettingsSession::SettingsSession(const QString &settingsFilePath, const QString &profilesDir)
	: m_settingsFilePath(settingsFilePath), m_profilesDir(profilesDir)
{
	load();
}

bool SettingsSession::isValidProfileName(const QString &profileName) const
{
	if (profileName.isEmpty() || profileName != profileName.trimmed())
		return false;
	if (profileName.startsWith('.') || profileName.endsWith('.') || isReservedDeviceName(profileName))
		return false;
	constexpr QStringView kInvalidProfileCharacters = uR"(<>:"/\|?*)";
	return !std::ranges::any_of(profileName,
								[&](QChar ch)
								{
									return ch.unicode() < 0x20 || kInvalidProfileCharacters.contains(ch);
								});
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
		settings.value(setting_keys::executor_type, static_cast<int>(DEFAULT_EXECUTOR_TYPE)).toInt(&ok);
	if (!ok)
	{
		qWarning() << "Invalid executor type in settings; using default";
		m_executorType = DEFAULT_EXECUTOR_TYPE;
	}
	else
	{
		m_executorType = parseExecutorType(savedExecutorType, DEFAULT_EXECUTOR_TYPE);
	}

	QString savedProfile = settings.value(setting_keys::profiles_active, DEFAULT_PROFILE_NAME).toString();
	if (!isValidProfileName(savedProfile))
	{
		qWarning() << "Invalid active profile name in settings; using default:" << savedProfile;
		savedProfile = DEFAULT_PROFILE_NAME;
	}

	m_preservedOriginalPaths.clear();
	QDir profilesDir(m_profilesDir);
	if (profilesDir.exists())
	{
		const QFileInfoList files =
			profilesDir.entryInfoList(QStringList{PROFILE_FILE_FILTER}, QDir::Files, QDir::Name);
		for (const QFileInfo &file : files)
		{
			const QString name = file.completeBaseName();
			if (!isValidProfileName(name))
				continue;
			KeymapProfile profile;
			const bool loaded = profile.load(file.absoluteFilePath());
			if (!loaded)
				qWarning() << "Failed to load profile" << name
						   << "- original file will be preserved:" << file.absoluteFilePath();
			if (!loaded && QFile::exists(file.absoluteFilePath()))
				m_preservedOriginalPaths.insert(name, file.absoluteFilePath());
			m_profiles[name] = std::move(profile);
		}
	}

	if (m_profiles.isEmpty())
		m_profiles.insert(DEFAULT_PROFILE_NAME, KeymapProfile());
	if (!m_profiles.contains(savedProfile))
	{
		const QString existingKey = existingProfileKey(m_profiles, savedProfile);
		if (existingKey.isEmpty())
			m_profiles.insert(savedProfile, KeymapProfile());
		else
			savedProfile = existingKey;
	}

	m_activeProfileName = savedProfile;
	m_activeProfileDirty = false;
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

KeymapProfile &SettingsSession::mutableActiveProfile()
{
	auto it = m_profiles.find(m_activeProfileName);
	Q_ASSERT(it != m_profiles.end());
	return it.value();
}

void SettingsSession::markActiveProfileEdited()
{
	m_activeProfileDirty = true;
	m_preservedOriginalPaths.remove(m_activeProfileName);
}

void SettingsSession::setButtonBinding(GamepadButtons button, const InputBinding &binding)
{
	mutableActiveProfile().setButtonBinding(button, binding);
	markActiveProfileEdited();
}

void SettingsSession::setThumbstickInput(Thumbstick thumbstick, const ThumbstickInput &input)
{
	mutableActiveProfile().setThumbstickInput(thumbstick, input);
	markActiveProfileEdited();
}

void SettingsSession::setTriggerInput(Trigger trigger, const TriggerInput &input)
{
	mutableActiveProfile().setTriggerInput(trigger, input);
	markActiveProfileEdited();
}

QStringList SettingsSession::availableProfiles() const
{
	return m_profiles.keys();
}

ProfileChangeResult SettingsSession::switchProfile(const QString &profileName)
{
	using enum ProfileChangeResult;
	if (profileName.isEmpty())
		return EmptyName;
	if (!isValidProfileName(profileName))
		return InvalidName;
	const QString resolved = existingProfileKey(m_profiles, profileName);
	if (resolved.isEmpty())
		return NotFound;
	if (resolved == m_activeProfileName)
		return Ok;
	if (m_activeProfileDirty)
		return UnsavedChanges;

	m_activeProfileName = resolved;
	return Ok;
}

ProfileChangeResult SettingsSession::createProfile(const QString &profileName)
{
	using enum ProfileChangeResult;
	if (profileName.isEmpty())
		return EmptyName;
	if (!isValidProfileName(profileName))
		return InvalidName;
	if (m_activeProfileDirty)
		return UnsavedChanges;
	if (!existingProfileKey(m_profiles, profileName).isEmpty())
		return AlreadyExists;

	m_profiles.insert(profileName, activeProfile());
	m_preservedOriginalPaths.remove(profileName);
	m_activeProfileName = profileName;
	return Ok;
}

ProfileChangeResult SettingsSession::deleteProfile(const QString &profileName)
{
	using enum ProfileChangeResult;
	if (profileName.isEmpty())
		return EmptyName;
	if (!isValidProfileName(profileName))
		return InvalidName;
	if (m_activeProfileDirty)
		return UnsavedChanges;
	const QString resolved = existingProfileKey(m_profiles, profileName);
	if (resolved.isEmpty())
		return NotFound;
	if (m_profiles.size() <= 1)
		return LastProfile;

	if (resolved == m_activeProfileName)
	{
		const QStringList names = m_profiles.keys();
		for (const QString &name : names)
		{
			if (name != resolved)
			{
				m_activeProfileName = name;
				break;
			}
		}
	}
	m_profiles.remove(resolved);
	m_preservedOriginalPaths.remove(resolved);
	return Ok;
}

void SettingsSession::restoreDefaults()
{
	m_mouseSensitivity = DEFAULT_MOUSE_SENSITIVITY * MOUSE_SENSITIVITY_MULTIPLIER;
	m_port = DEFAULT_PORT_NUMBER;
	m_executorType = DEFAULT_EXECUTOR_TYPE;
	mutableActiveProfile().resetToDefaults();
	markActiveProfileEdited();
}

int SettingsSession::triggerThresholdPercent(float threshold)
{
	const float clamped = normalizeTriggerThreshold(threshold);
	return static_cast<int>(std::lround(clamped * kTriggerThresholdPercentScale));
}

float SettingsSession::triggerThresholdFromPercent(double percent)
{
	if (!std::isfinite(percent))
		return kDefaultTriggerThreshold;
	const double clamped = std::clamp(percent, 0.0, static_cast<double>(kTriggerThresholdPercentScale));
	return normalizeTriggerThreshold(static_cast<float>(clamped / kTriggerThresholdPercentScale));
}

CommitResult SettingsSession::commit()
{
	QDir profilesDir(m_profilesDir);
	const QFileInfo profilesDirInfo(QDir::cleanPath(profilesDir.absolutePath()));
	QDir profilesParent = profilesDirInfo.dir();
	if (!profilesParent.exists() && !profilesParent.mkpath("."))
	{
		qWarning() << "Failed to create profiles directory parent:" << profilesParent.absolutePath();
		return {CommitStatus::Failed, {}};
	}

	QTemporaryDir stagingDir(stagingDirectoryTemplate(profilesParent, profilesDirInfo));
	if (!stagingDir.isValid())
	{
		qWarning() << "Failed to create staging directory for profiles:" << m_profilesDir;
		return {CommitStatus::Failed, {}};
	}

	QDir stagingRoot(stagingDir.path());
	const QString newProfilesPath = stagingRoot.filePath(NEW_PROFILES_DIR_NAME);
	if (!QDir().mkpath(newProfilesPath))
	{
		qWarning() << "Failed to create staging profiles directory:" << newProfilesPath;
		return {CommitStatus::Failed, {}};
	}
	const QDir stagedProfilesDir(newProfilesPath);
	if (!stageProfiles(m_profiles, m_preservedOriginalPaths, stagedProfilesDir))
		return {CommitStatus::Failed, {}};

	const QString stagedSettingsPath = stagingRoot.filePath(SETTINGS_FILE_NAME);
	if (!stageSettings(stagedSettingsPath,
					   m_settingsFilePath,
					   m_mouseSensitivity / MOUSE_SENSITIVITY_MULTIPLIER,
					   m_port,
					   m_executorType,
					   m_activeProfileName))
		return {CommitStatus::Failed, {}};

	const QString oldSettingsPath = stagingRoot.filePath(OLD_SETTINGS_FILE_NAME);
	const bool settingsExisted = QFile::exists(m_settingsFilePath);
	if (settingsExisted && !QFile::copy(m_settingsFilePath, oldSettingsPath))
	{
		qWarning() << "Failed to back up settings file:" << m_settingsFilePath;
		return {CommitStatus::Failed, {}};
	}
	if (!replaceFile(stagedSettingsPath, m_settingsFilePath))
	{
		qWarning() << "Failed to replace settings file:" << m_settingsFilePath;
		return {CommitStatus::Failed, {}};
	}

	const QString liveProfilesPath = profilesDirInfo.absoluteFilePath();
	const QString oldProfilesPath = stagingRoot.filePath(OLD_PROFILES_DIR_NAME);
	bool oldProfilesMoved = false;
	std::vector<std::pair<QString, QString>> movedEntries;
	auto rollbackAfterFailure = [&]() -> CommitResult
	{
		const bool entriesRestored = restoreMovedEntries(movedEntries);
		if (!entriesRestored || !rollbackCommit(liveProfilesPath,
												oldProfilesPath,
												oldProfilesMoved,
												m_settingsFilePath,
												oldSettingsPath,
												settingsExisted))
		{
			stagingDir.setAutoRemove(false);
			qCritical() << "Rollback failed; backups retained at:" << stagingDir.path();
			return {CommitStatus::RollbackFailed, stagingDir.path()};
		}
		return {CommitStatus::Failed, {}};
	};

	if (QFile::exists(liveProfilesPath))
	{
		if (!QDir().rename(liveProfilesPath, oldProfilesPath))
		{
			qWarning() << "Failed to move existing profiles directory to backup:" << liveProfilesPath;
			return rollbackAfterFailure();
		}
		oldProfilesMoved = true;
		if (!carryOverUnmanagedEntries(oldProfilesPath,
									   stagedProfilesDir,
									   m_profiles,
									   m_preservedOriginalPaths,
									   movedEntries))
			return rollbackAfterFailure();
	}
	if (!QDir().rename(newProfilesPath, liveProfilesPath))
	{
		qWarning() << "Failed to install new profiles directory:" << liveProfilesPath;
		return rollbackAfterFailure();
	}

	m_activeProfileDirty = false;
	return {CommitStatus::Ok, {}};
}
