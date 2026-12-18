// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QToolButton>

class TfStyle;

// Picks one of tf's 256 colours: the 16 named ones from its menu, any other
// through the colour dialog (the nearest of the 256 is used).
class ColorButton : public QToolButton {
    Q_OBJECT
public:
    ColorButton(const TfStyle *style, const QString &noneText, QWidget *parent = nullptr);

    int color() const { return m_color; }	// -1: none
    void setColor(int color);

signals:
    void colorChanged(int color);

private:
    void pick(int color);
    QIcon swatch(int color) const;

    const TfStyle *m_style;
    QString m_noneText;
    int m_color = -1;
};
