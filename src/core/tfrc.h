// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "highlightrule.h"
#include "worlddef.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

// tf /def lines that are highlights, read from and written back to a .tfrc.
// A line is a highlight QtFugue can edit when it is
//     /def [-p<n>] [-F] [-q] (-P<n><attrs> | -a<attrs>) [-w<world>]
//          -mregexp -t<pattern> [name] [=]
// with attrs made of B, u, C<colour> and Cbg<colour>, and no body.  The
// options may come in any order.  ";/def ..." is the same rule, turned off.
namespace TfDef {
// The line as a rule (priority, pattern, case, part, colours, world).
bool parseHighlight(const QString &line, HighlightRule *rule);
// The line with the rule's values, keeping its other options, its name and
// the order of its options.  An empty line gives a new /def.
QString rewrite(const QString &line, const HighlightRule &rule);
// A tf command that removes the trigger the line defined, from a running tf.
QString purgeCommand(const QString &line);
} // namespace TfDef

class TfrcFile {
public:
    // The file QtFugue has tf read at startup: QtFugue's own tfrc
    // (Paths::tfrc()), else ~/.tfrc, ~/tfrc, ./.tfrc or ./tfrc, the first
    // that exists; empty when none does.
    static QString defaultPath();

    bool load(const QString &path);
    QString path() const { return m_path; }
    // Where saves go, when not to the file read: the first save writes the
    // file, changed, there (the one read is left as it is), and from then
    // on path() is that one.
    void setSaveTo(const QString &path) { m_saveTo = path; }
    QString savePath() const { return m_saveTo.isEmpty() ? m_path : m_saveTo; }
    bool exists() const { return m_loaded; }

    // the highlights in the file, with inTfrc and tfrcLine set
    QList<HighlightRule> highlights() const;

    // Writes the rules with inTfrc set: changed lines rewritten in place,
    // missing ones removed, new ones added at the end.  A backup of the
    // file as it was goes to <file>.qtfugue-backup.  tfCommands gets what a
    // running tf needs to match the file.  Fails, changing nothing, when
    // the file changed since load().
    bool save(const QList<HighlightRule> &rules, QStringList *tfCommands, QString *error);

    // What a running tf that read <before> needs for the highlights here.
    QStringList highlightCommands(const TfrcFile &before) const;
    // The lines that say anything else than highlights() and worlds() do
    QStringList otherLines() const;

    // the whole file, for the tfrc editor (empty when there's none)
    QString text() const { return QString::fromUtf8(m_original); }
    // Writes text as the whole file, with save()'s check, backup and save
    // place.  With no file read, makes savePath() (readable by you only).
    bool saveText(const QString &text, QString *error);

    // the /addworld lines QtFugue can edit, with inTfrc and tfrcLine set
    QList<WorldDef> worlds() const;
    // Writes the worlds with inTfrc set, as save() writes highlights (and
    // with the same backup and check).  The running tf is the caller's.
    bool saveWorlds(const QList<WorldDef> &worlds, QString *error);

private:
    // the file unchanged since load()?  error says which dialog to reopen
    bool unchanged(const QString &dialog, QString *error) const;
    // lines, without those removed, then those added; backup, then write
    bool write(const QStringList &lines, const QList<bool> &removed, const QStringList &added,
               QString *error);

    QString m_path;
    QString m_saveTo;
    bool m_loaded = false;
    QByteArray m_original;	// the file as read
    QStringList m_lines;	// without line ends
    QString m_eol = QStringLiteral("\n");
    bool m_finalEol = true;
};
