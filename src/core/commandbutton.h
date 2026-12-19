// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>

class QSettings;

// A button that sends a command to the world in the current tab, as if
// typed there (so tf commands and macros work too).
struct CommandButton {
    QString label;
    QString command;	// one command per line
    QString key{};	// that presses it, as QKeySequence's PortableText

    bool operator==(const CommandButton &o) const 
    {
        return label == o.label && command == o.command && key == o.key;
    }
};

namespace CommandButtons {
QList<CommandButton> load(QSettings &settings);
void save(QSettings &settings, const QList<CommandButton> &buttons);
} // namespace CommandButtons
