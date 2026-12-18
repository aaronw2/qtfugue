// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

QString Paths::configDir()
{
#ifdef Q_OS_WIN
    // AppData\Roaming\<organization>\<application>
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#else
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QLatin1Char('/') + QCoreApplication::applicationName().toLower();
#endif
}

QString Paths::settingsFile()
{
#ifdef Q_OS_WIN
    return configDir() + QStringLiteral("/qtfugue.ini");
#else
    return configDir() + QStringLiteral("/qtfugue.conf");
#endif
}

QString Paths::tfrc()
{
    return configDir() + QStringLiteral("/tfrc");
}

void Paths::migrateSettings()
{
    if (QFileInfo::exists(settingsFile()))
        return;
    const QSettings old;	// Qt's own place for this application's settings
    const QStringList keys = old.allKeys();
    if (keys.isEmpty())
        return;
    AppSettings now;
    for (const QString &k : keys)
        now.setValue(k, old.value(k));
    now.sync();
}
