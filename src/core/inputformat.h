// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

class QSettings;

// How a typed line is sent: as typed, or wrapped as a say, whisper, page,
// spoof, shout or OOC (out of character).  The wrappers are
// templates with {to} (whisper and page) and {text}, set to TinyMUCK/Fuzzball's
// commands by default.
struct InputFormats {
    enum Mode { Command, Say, Whisper, Page, Spoof, Shout, Ooc, ModeCount,
                PageMail };	// a page left as mail: Page with its box ticked, not a button

    QString say = QStringLiteral("\"{text}");
    QString whisper = QStringLiteral("whisper {to}={text}");
    QString page = QStringLiteral("page {to}={text}");
    QString pageMail = QStringLiteral("page #mail {to}={text}");
    QString spoof = QStringLiteral("spoof {text}");
    QString shout = QStringLiteral("@shout {text}");	// Fuzzball's starter database
    QString ooc = QStringLiteral(";{text}");
    int limit = 1024;	// the server's longest line, in bytes

    static bool needsTarget(Mode m) { return m == Whisper || m == Page || m == PageMail; }
    static QString modeName(Mode m);	// translated, for the selector

    QString format(Mode m) const;
    // The line the world receives.  Command mode, and a line starting with
    // "/" (a tf command) in any mode, are sent as typed.
    QString compose(Mode m, const QString &target, const QString &text) const;
    // UTF-8 bytes of the longest line the server would receive
    int longestLine(Mode m, const QString &target, const QString &text) const;

    static InputFormats load(QSettings &settings);
    void save(QSettings &settings) const;
    bool operator==(const InputFormats &o) const;
};
