// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QList>
#include <QString>

// The colours of the output and status line (tf's 16 ANSI colours among
// them) and, in every theme but Classic, of the whole window.  Besides the
// built-in ones, each <name>.theme file in the configuration folder's
// "themes" is a theme: see docs/help.md for what can be in it.
struct Theme {
    QString id;	// what the setting holds: a file's name, or the English name
    QString name;	// for the menu

    // the output and status line
    QColor background, foreground, link;
    QColor ansi[16];
    // Adjust colours from the server that would be hard to read on the
    // background; otherwise they are shown exactly as sent.
    bool legible = true;

    // the rest of the window; window invalid: the desktop's own look
    QColor window, windowText, input, button, selection, selectedText;

    static QList<Theme> all();	// built-in ones first
    static Theme find(const QString &id);	// Classic if there is no such theme
    static QString directory();	// for theme files
    void applyToApplication() const;	// the window's colours
};
