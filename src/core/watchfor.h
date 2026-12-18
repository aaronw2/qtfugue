// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

class QSettings;

// How names on a world's watchfor list are highlighted, by tf-lib's
// watchfor.tf (Options > Watchfor Names).
struct Watchfor {
    bool enabled = true;
    int foreground = 14;	// tf colour, -1 for unchanged: bright cyan
    int background = -1;	// -1 for none
    bool bold = true;
    bool underline = false;

    // tf's attributes for the look ("BCbrightcyan")
    QString tfAttributes() const;
    // What a running tf needs, once it has read its .tfrc: the script
    // loaded (once, whether or not the .tfrc loads it too), then its
    // settings.  With nothing to show, highlighting is off.
    QStringList tfCommands() const;

    static Watchfor load(QSettings &settings);
    void save(QSettings &settings) const;
};
