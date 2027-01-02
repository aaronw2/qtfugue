// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QComboBox>
#include <QStringList>

// Which world something is for: all of them, or one, which may be typed in
// (it needn't be defined yet).
class WorldCombo : public QComboBox {
    Q_OBJECT
public:
    explicit WorldCombo(const QStringList &worlds, QWidget *parent = nullptr);
    QString world() const;	// empty: all worlds
    void setWorld(const QString &world);
};
