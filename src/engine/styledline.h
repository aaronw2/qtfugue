// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QVector>

// One line of output, as tf's engine produced it: raw bytes (tf is 8-bit;
// the GUI decodes them) and tf attribute bits (engine/tf.h, attr_t) for
// each byte.  When attrs is empty, lineAttr applies to every byte.
struct StyledLine {
    QByteArray text;
    QVector<quint32> attrs;
    quint32 lineAttr = 0;

    quint32 attrAt(int i) const { return attrs.isEmpty() ? lineAttr : attrs.at(i); }
};
Q_DECLARE_METATYPE(StyledLine)
