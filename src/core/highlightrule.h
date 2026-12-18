// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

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
    QString world;	// empty: every world

    bool hasStyle() const { return foreground >= 0 || background >= 0 || bold || underline; }
    // tf's attribute string, e.g. "BCred,Cbgrgb001"
    QString tfAttributes() const;
    // tf's attribute bits (engine/tf.h), for previews
    quint32 attrBits() const;
    // The pattern as tf and QRegularExpression see it ("(?i)" added)
    QString effectivePattern() const;
    // Why the rule can't be defined, or empty
    QString problem() const;

    bool operator==(const HighlightRule &o) const;
    bool operator!=(const HighlightRule &o) const { return !(*this == o); }
};

namespace Highlights {
// tf's name for colour 0-255: red, brightblue, rgb530, gray12
QString tfColorName(int color);
// A tf quoted string: only \ and the quote are escaped, as tf reads them
QString tfQuote(const QString &s, QChar quote = QLatin1Char('\''));
// tf commands that replace every rule QtFugue defined with these
QStringList tfCommands(const QList<HighlightRule> &rules);
// the macro name prefix QtFugue's rules use
QString macroPrefix();

QList<HighlightRule> load(QSettings &settings);
void save(QSettings &settings, const QList<HighlightRule> &rules);
} // namespace Highlights
