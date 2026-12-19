// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

class QRegularExpression;
class QSettings;

// A highlight rule: a regular expression and how to show what it matches.
// The engine does the matching: each rule becomes a tf trigger (/def), so
// rules behave exactly like highlights written in a .tfrc.
struct HighlightRule {
    enum Part { WholeLine = -1, Match = 0 };	// or a group number, 1-9

    bool enabled = true;
    QString pattern;
    bool caseInsensitive = false;
    int part = Match;
    int foreground = -1;	// tf colour number 0-255, -1 for none
    int background = -1;
    bool bold = false;
    bool underline = false;
    QString sound;	// a file of the sounds folder to play, or empty
    int soundVolume = 100;	// 1-100, a percentage of the volume of all sounds
    QString world;	// empty: every world
    int priority = 10;	// tf's -p: where rules overlap, the higher wins

    // where the rule lives: QtFugue's settings, or a /def line in the .tfrc
    bool inTfrc = false;
    int tfrcLine = -1;	// its line in the .tfrc as read, -1 for a new one
    QString tfrcText;	// that line as read

    bool hasStyle() const { return foreground >= 0 || background >= 0 || bold || underline; }
    // tf's attribute string, e.g. "BCred,Cbgrgb001"
    QString tfAttributes() const;
    // tf's attribute bits (engine/tf.h), for previews
    quint64 attrBits() const;
    // The pattern as tf sees it: tf ignores case unless the pattern has a
    // capital letter, so "(?i)" or "(?-i)" is added where that differs.
    QString effectivePattern() const;
    // Why the rule can't be defined, or empty
    QString problem() const;

    // A new rule for a word or phrase as it stands: whole words, any case
    static HighlightRule forText(const QString &text);

    // the same rule, wherever it lives
    bool sameRule(const HighlightRule &o) const;
    bool operator==(const HighlightRule &o) const;
    bool operator!=(const HighlightRule &o) const { return !(*this == o); }
};

namespace Highlights {
// tf's name for colour 0-255: red, brightblue, rgb530, gray12
QString tfColorName(int color);
// A tf quoted string: only \ and the quote are escaped, as tf reads them
QString tfQuote(const QString &s, QChar quote = QLatin1Char('\''));
// tf's rule: a pattern with a capital letter (not after \) is case sensitive
bool tfCaseSensitive(const QString &pattern);
// a QRegularExpression that matches as tf's regexp would
QRegularExpression tfRegex(const QString &effectivePattern);
// Whether a rule can play a file of this name: a sound file, with nothing in
// its name that tf would read as anything else in a macro's body
bool isSoundName(const QString &name);
// what plays the rule's sound: /play -v50 page.wav
QString playCommand(const HighlightRule &rule);
// tf commands that replace every rule QtFugue's settings hold with these
// (rules in the .tfrc are left out)
QStringList tfCommands(const QList<HighlightRule> &rules);
// the macro name prefix QtFugue's rules use
QString macroPrefix();

QList<HighlightRule> load(QSettings &settings);
void save(QSettings &settings, const QList<HighlightRule> &rules);
} // namespace Highlights
