// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class QSettings;

// A world as /addworld defines it, and what QtFugue adds: whether an SSL
// connection checks the server's certificate, and whether the character
// and password are kept in the system's password manager.
struct WorldDef {
    QString name;
    QString type;	// tf's -T: tiny, lp, telnet, ...
    QString host;
    QString port;	// a number, or a service name tf accepts
    QString character;
    QString password;
    QString mfile;	// macro file loaded when the world connects
    QString srchost;	// tf's -s
    bool ssl = false;	// -x
    bool noProxy = false;	// -p
    bool echo = false;	// -e

    bool verifyCertificate = false;	// QtFugue's
    // QtFugue's: the SHA-256 fingerprint of a certificate the user trusts for
    // this world though it isn't valid (a server's self-signed one)
    QString trustedCertificate;
    bool inPasswordManager = false;	// QtFugue's: character and password there
    bool inTfrc = false;	// an /addworld line in the .tfrc
    int tfrcLine = -1;	// its line, or -1 for a new one
    QString originalName;	// as it was defined before editing; empty for a new world

    bool isDefault() const { return name.compare(QLatin1String("default"), Qt::CaseInsensitive) == 0; }
    // the same definition for tf (QtFugue's own options aside)
    bool sameForTf(const WorldDef &o) const;
    bool sameCredentials(const WorldDef &o) const
    {
        return character == o.character && password == o.password;
    }
};

// /addworld lines in a tf file.
namespace TfAddworld {
// The line as a world: /addworld [-pxe] [-T<type>] [-s<srchost>] <name>
// [<char> <pass>] <host> <port> [<file>], or the shorter forms tf takes.
bool parse(const QString &line, WorldDef *world);
// An /addworld line for the world (keeping the line's indentation).  The
// character and password are left out when inPasswordManager.
QString write(const WorldDef &world, const QString &oldLine = QString());
} // namespace TfAddworld

namespace Worlds {
// QtFugue's own worlds (not the .tfrc's), from its settings.
QList<WorldDef> load(QSettings &settings);
// Saves the worlds not in the .tfrc, and QtFugue's options for all of them.
void save(QSettings &settings, const QList<WorldDef> &worlds);
// QtFugue's options (certificate, password manager) for worlds read from
// the .tfrc.
void loadOptions(QSettings &settings, QList<WorldDef> *worlds);

// The tf command that defines the world in a running tf: addworld(), with
// no character or password (those reach tf another way: Engine).
QString defineCommand(const WorldDef &world);
QString undefineCommand(const QString &name);

// What's wrong with worlds[index] (empty when nothing): no name, a name tf
// won't take, a name used twice, a port that isn't one...
QString problem(const QList<WorldDef> &worlds, int index);

// tf's world types, for a list to choose from (one may type others)
QStringList knownTypes();

// The names QtFugue keeps options for (certificate, password manager),
// with them: for worlds from any file, before the .tfrc is read.
struct Options {
    bool verifyCertificate = false;
    QString trustedCertificate;
    bool inPasswordManager = false;

    bool operator==(const Options &o) const
    {
        return verifyCertificate == o.verifyCertificate && trustedCertificate == o.trustedCertificate
            && inPasswordManager == o.inPasswordManager;
    }
};
QHash<QString, Options> allOptions(QSettings &settings);
} // namespace Worlds
