// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "commandbutton.h"

#include <QSettings>

QList<CommandButton> CommandButtons::load(QSettings &s)
{
    QList<CommandButton> buttons;
    if (!s.contains(QStringLiteral("buttons/size"))) {
        // first run: a few to start from
        for (const char *c : {"wa", "wf", "ws"})
            buttons << CommandButton{QString::fromLatin1(c), QString::fromLatin1(c)};
        return buttons;
    }
    const int n = s.beginReadArray(QStringLiteral("buttons"));
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        CommandButton b{s.value(QStringLiteral("label")).toString(),
                        s.value(QStringLiteral("command")).toString(),
                        s.value(QStringLiteral("key")).toString(),
                        s.value(QStringLiteral("world")).toString()};
        if (!b.label.isEmpty() && !b.command.isEmpty())
            buttons << b;
    }
    s.endArray();
    return buttons;
}

void CommandButtons::save(QSettings &s, const QList<CommandButton> &buttons)
{
    s.remove(QStringLiteral("buttons"));
    s.beginWriteArray(QStringLiteral("buttons"), int(buttons.size()));
    for (int i = 0; i < buttons.size(); ++i) {
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("label"), buttons.at(i).label);
        s.setValue(QStringLiteral("command"), buttons.at(i).command);
        if (!buttons.at(i).key.isEmpty())
            s.setValue(QStringLiteral("key"), buttons.at(i).key);
        if (!buttons.at(i).world.isEmpty())
            s.setValue(QStringLiteral("world"), buttons.at(i).world);
    }
    s.endArray();
}
