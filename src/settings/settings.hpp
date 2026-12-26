#pragma once

#include <QString>

/**
 * @brief A namespace to maintain the key names for settings.
 *
 * @note
 * From the [docs](https://doc.qt.io/qt-6/qsettings.html#Format-enum):
 *
 * > The INI file format has severe restrictions on the syntax of a key.
 * > Qt works around this by using % as an escape character in keys.
 * > In addition, if you save a top-level setting (a key with no slashes in it, e.g., "someKey"),
 * > it will appear in the INI file's "General" section.
 * > To avoid overwriting other keys, if you save something using a key such as "General/someKey",
 * > the key will be located in the "%General" section, not in the "General" section.
 */
namespace setting_keys
{
const QString mouse_sensitivity = "mouse_setting/mouse_sensitivity";
const QString executor_type = "server/executor_type";
const QString server_port = "server/port";
const QString profiles_active = "profiles/active";
} // namespace setting_keys
