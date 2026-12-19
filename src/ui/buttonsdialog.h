// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/commandbutton.h"
#include "hotkeyedit.h"

#include <QDialog>

class QLabel;
class QPushButton;
class QTableWidget;

// The command buttons: a label, the command(s) each sends and a key for it.
class ButtonsDialog : public QDialog {
    Q_OBJECT
public:
    // used: keys the buttons can't have
    ButtonsDialog(const QList<CommandButton> &buttons, const QList<HotKeyEdit::Used> &used,
                  QWidget *parent = nullptr);
    QList<CommandButton> buttons() const;

private:
    void addRow(const CommandButton &b);
    void move(int delta);
    void updateButtons();
    void keyChanged(const QKeySequence &key);
    QString keyProblem(int row) const;
    bool checkAll();

    QList<HotKeyEdit::Used> m_used;
    QTableWidget *m_table;
    HotKeyEdit *m_key;	// of the selected button
    QLabel *m_problem;
    QPushButton *m_remove, *m_up, *m_down;
};
