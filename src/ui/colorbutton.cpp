// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "colorbutton.h"

#include "core/highlightrule.h"
#include "tfstyle.h"

#include <QColorDialog>
#include <QMenu>
#include <QPainter>
#include <QPixmap>

ColorButton::ColorButton(const TfStyle *style, const QString &noneText, QWidget *parent)
    : QToolButton(parent), m_style(style), m_noneText(noneText)
{
    setPopupMode(QToolButton::InstantPopup);
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *menu = new QMenu(this);
    QAction *none = menu->addAction(noneText);
    connect(none, &QAction::triggered, this, [this] { pick(-1); });
    menu->addSeparator();
    for (int c = 0; c < 16; ++c) {
        QAction *a = menu->addAction(swatch(c), Highlights::tfColorName(c));
        connect(a, &QAction::triggered, this, [this, c] { pick(c); });
    }
    menu->addSeparator();
    QAction *other = menu->addAction(tr("Other Colour..."));
    connect(other, &QAction::triggered, this, [this] {
        const QColor start = m_color >= 0 ? m_style->color(m_color) : m_style->foreground();
        const QColor c = QColorDialog::getColor(start, this, tr("Choose a Colour"));
        if (c.isValid())
            pick(m_style->nearest(c));
    });
    setMenu(menu);
    setColor(-1);
}

QIcon ColorButton::swatch(int color) const
{
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setPen(palette().color(QPalette::WindowText));
    p.setBrush(m_style->color(color));
    p.drawRect(0, 0, 15, 15);
    return QIcon(pm);
}

void ColorButton::setColor(int color)
{
    m_color = (color >= 0 && color <= 255) ? color : -1;
    setText(m_color >= 0 ? Highlights::tfColorName(m_color) : m_noneText);
    setIcon(m_color >= 0 ? swatch(m_color) : QIcon());
}

void ColorButton::pick(int color)
{
    if (color == m_color)
        return;
    setColor(color);
    emit colorChanged(m_color);
}
