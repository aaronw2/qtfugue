// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/commandbutton.h"

#include <QDialog>

class QPushButton;
class QTableWidget;

// The command buttons: a label and the command(s) each sends.
class ButtonsDialog : public QDialog {
    Q_OBJECT
public:
    explicit ButtonsDialog(const QList<CommandButton> &buttons, QWidget *parent = nullptr);
    QList<CommandButton> buttons() const;

private:
    void addRow(const CommandButton &b);
    void move(int delta);
    void updateButtons();

    QTableWidget *m_table;
    QPushButton *m_remove, *m_up, *m_down;
};
