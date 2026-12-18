// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "watchfor.h"
#include "highlightrule.h"

#include <QSettings>

QString Watchfor::tfAttributes() const
{
    HighlightRule r;
    r.foreground = foreground;
    r.background = background;
    r.bold = bold;
    r.underline = underline;
    return r.tfAttributes();
}

QStringList Watchfor::tfCommands() const
{
    const QString attrs = tfAttributes();
    const bool on = enabled && !attrs.isEmpty();
    QStringList cmds;
    // %{TFLIBDIR}: QtFugue's library, whatever folder the .tfrc /cd'd to;
    // /require: not again if the .tfrc loaded it, which would forget the
    // lists kept
    cmds << QStringLiteral("/eval /require -q %{TFLIBDIR}/watchfor.tf");
    if (on)
        cmds << QStringLiteral("/set watchfor_attr=") + attrs;
    cmds << QStringLiteral("/set watchfor_enabled=") + (on ? QLatin1Char('1') : QLatin1Char('0'))
         << QStringLiteral("/watchfor_refresh");
    return cmds;
}

Watchfor Watchfor::load(QSettings &s)
{
    Watchfor w;
    s.beginGroup(QStringLiteral("watchfor"));
    w.enabled = s.value(QStringLiteral("enabled"), w.enabled).toBool();
    w.foreground = s.value(QStringLiteral("foreground"), w.foreground).toInt();
    w.background = s.value(QStringLiteral("background"), w.background).toInt();
    w.bold = s.value(QStringLiteral("bold"), w.bold).toBool();
    w.underline = s.value(QStringLiteral("underline"), w.underline).toBool();
    s.endGroup();
    return w;
}

void Watchfor::save(QSettings &s) const
{
    s.beginGroup(QStringLiteral("watchfor"));
    s.setValue(QStringLiteral("enabled"), enabled);
    s.setValue(QStringLiteral("foreground"), foreground);
    s.setValue(QStringLiteral("background"), background);
    s.setValue(QStringLiteral("bold"), bold);
    s.setValue(QStringLiteral("underline"), underline);
    s.endGroup();
}
