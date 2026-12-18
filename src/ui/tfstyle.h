// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/styledline.h"

#include <QColor>
#include <QFont>
#include <QString>
#include <QTextCharFormat>
#include <QVector>

// How tf's text attributes look on screen: tf's 256 colour numbers (0-15 the
// ANSI colours, 16-255 xterm's cube and grey ramp) and 24-bit colours, bold,
// dim, italic, underline, strikethrough, reverse.
class TfStyle {
public:
    TfStyle();

    QColor foreground() const { return m_fg; }
    QColor background() const { return m_bg; }
    QColor color(int index) const;
    // the same, with a line's 24-bit colours (256 and up)
    QColor color(int index, const QVector<QRgb> &lineColors) const;
    // text over a limit, e.g. a line too long for the server
    QColor warning() const { return m_palette[1]; }
    // web links in the output
    QColor link() const { return m_palette[117]; }
    // the wavy line under a misspelled word in the input box
    QColor misspelled() const { return m_palette[9]; }
    // nearest of the 256 colours
    int nearest(const QColor &c) const;
    QFont font() const { return m_font; }
    void setFont(const QFont &font) { m_font = font; }

    // The format for tf attribute bits (engine/attrbits.h); lineColors are
    // the line's 24-bit colours (StyledLine::colors).
    QTextCharFormat format(quint64 attr, const QVector<QRgb> &lineColors = {}) const;

    // A line split into runs of equal attributes, decoded to text.
    struct Run {
        QString text;
        quint64 attr;
    };
    QVector<Run> runs(const StyledLine &line) const;
    // the line as rich text for a QLabel, spaces kept
    QString html(const StyledLine &line) const;

    // Bytes from the server: UTF-8 when valid, else Latin-1 (old MUDs).
    static QString decode(const QByteArray &bytes);

private:
    QColor m_fg, m_bg;
    QColor m_palette[256];
    QFont m_font;
};
