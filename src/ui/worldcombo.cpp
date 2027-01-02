// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldcombo.h"

WorldCombo::WorldCombo(const QStringList &worlds, QWidget *parent) : QComboBox(parent)
{
    setEditable(true);
    addItem(tr("All worlds"), QString());
    for (const QString &w : worlds)
        if (w.compare(QLatin1String("default"), Qt::CaseInsensitive) != 0)
            addItem(w, w);
}

QString WorldCombo::world() const
{
    const QString w = currentText().trimmed();
    return w == itemText(0) ? QString() : w;
}

void WorldCombo::setWorld(const QString &world)
{
    const int i = world.isEmpty() ? 0 : findData(world, Qt::UserRole, Qt::MatchFixedString);
    if (i >= 0)
        setCurrentIndex(i);
    else
        setEditText(world);
}
