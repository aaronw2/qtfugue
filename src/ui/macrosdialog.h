// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/commandmacro.h"
#include "hotkeyedit.h"

#include <QDialog>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class TfStyle;
class WorldCombo;

// Command macros: a list, and an editor for the selected macro.
class MacrosDialog : public QDialog {
    Q_OBJECT
public:
    // used: keys the macros can't have
    MacrosDialog(const QList<CommandMacro> &macros, const TfStyle *style,
                 const QList<HotKeyEdit::Used> &used, const QStringList &worlds, QWidget *parent = nullptr);
    QList<CommandMacro> macros() const { return m_macros; }

private:
    void addMacro();
    void removeMacro();
    void move(int delta);
    void select(int row);
    void loadEditor();
    void editorChanged();
    void refreshItem(int row);
    void refreshProblem();
    QString problem(int index) const;
    bool checkAll();

    QList<CommandMacro> m_macros;
    QList<HotKeyEdit::Used> m_used;
    int m_current = -1;
    bool m_loading = false;

    QListWidget *m_list;
    QPushButton *m_add, *m_remove, *m_up, *m_down;
    QWidget *m_editor;
    QLineEdit *m_name;
    QPlainTextEdit *m_commands;
    QDoubleSpinBox *m_delay;
    QPlainTextEdit *m_stopWords;
    QCheckBox *m_regex;
    QCheckBox *m_onButtonBar;
    HotKeyEdit *m_key;
    WorldCombo *m_world;
    QLabel *m_problem;
};
