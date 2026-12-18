// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSettings>
#include <QString>

namespace Paths {
// QtFugue's configuration folder: ~/.config/qtfugue (or under
// $XDG_CONFIG_HOME) on Linux, %APPDATA%\QtFugue\QtFugue on Windows.  The
// folder is named after the application, so tests keep theirs apart.
QString configDir();
// the settings file in it (qtfugue.conf; qtfugue.ini on Windows)
QString settingsFile();
// QtFugue's own tfrc in it, read in place of ~/.tfrc when it exists
QString tfrc();
// Once, when there's no settings file yet: copy the settings Qt kept in
// its own place (~/.config/QtFugue/QtFugue.conf, or the Windows registry)
// into it.  The old ones are left as they were.
void migrateSettings();
} // namespace Paths

// QtFugue's settings, in Paths::settingsFile()
class AppSettings : public QSettings {
public:
    AppSettings() : QSettings(Paths::settingsFile(), QSettings::IniFormat) {}
};
