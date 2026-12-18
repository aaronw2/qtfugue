// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QRgb>
#include <QVector>

// One line of output, as tf's engine produced it: raw bytes (tf is 8-bit;
// the GUI decodes them) and tf attribute bits (engine/attrbits.h) for each
// byte.  When attrs is empty, lineAttr applies to every byte.  Colour
// numbers 0-255 are xterm's; 256 + i is the 24-bit colour colors[i].
struct StyledLine {
    QByteArray text;
    QVector<quint64> attrs;
    quint64 lineAttr = 0;
    QVector<QRgb> colors;

    quint64 attrAt(int i) const { return attrs.isEmpty() ? lineAttr : attrs.at(i); }
};
Q_DECLARE_METATYPE(StyledLine)
