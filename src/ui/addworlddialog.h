// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/worlddef.h"

#include <QDialog>

#include <functional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class TfStyle;

// World › Add World: what a new world needs, and a check of the server's
// certificate. WorldsDialog has the rest (its type, where it is saved).
class AddWorldDialog : public QDialog {
    Q_OBJECT
public:
    // existing: the names already used
    AddWorldDialog(const QList<WorldDef> &existing, const TfStyle *style, QWidget *parent = nullptr);

    // Saves the world; returns false, keeping the dialog open, when it couldn't.
    void setApplier(std::function<bool(const WorldDef &)> apply) { m_apply = std::move(apply); }

private:
    WorldDef world() const;
    void changed();
    void add();

    QList<WorldDef> m_existing;
    std::function<bool(const WorldDef &)> m_apply;
    QLineEdit *m_name, *m_host, *m_port, *m_character, *m_password;
    QCheckBox *m_ssl, *m_verify, *m_passwordManager;
    QLabel *m_problem;
    QPushButton *m_add;
};
