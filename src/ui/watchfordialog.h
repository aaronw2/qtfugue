// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/watchfor.h"

#include <QDialog>

class ColorButton;
class QCheckBox;
class TfStyle;

// Whether and how names on the watchfor list are highlighted.
class WatchforDialog : public QDialog {
    Q_OBJECT
public:
    WatchforDialog(const Watchfor &watchfor, const TfStyle *style, QWidget *parent = nullptr);
    Watchfor watchfor() const;

private:
    void load(const Watchfor &w);
    void updateEnabled();
    QCheckBox *m_enabled, *m_bold, *m_underline;
    ColorButton *m_fg, *m_bg;
};
