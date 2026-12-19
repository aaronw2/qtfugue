// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/worlddef.h"

#include <QDialog>

#include <functional>

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class TfStyle;

// The worlds tf connects to: a list, and an editor for the selected one
// (where it is, the login, SSL and its certificate, where it is saved).
class WorldsDialog : public QDialog {
    Q_OBJECT
public:
    // tfrcPath: the .tfrc worlds can be saved in, or empty for none
    WorldsDialog(const QList<WorldDef> &worlds, const TfStyle *style,
                 const QString &tfrcPath = QString(), QWidget *parent = nullptr);
    ~WorldsDialog() override;

    QList<WorldDef> worlds() const { return m_worlds; }
    // after Apply: the worlds as saved (the .tfrc's lines may have moved)
    void setWorlds(const QList<WorldDef> &worlds);

    // Saves and applies the worlds (Apply and OK); returns false, keeping
    // the dialog open, when it couldn't.
    void setApplier(std::function<bool(const QList<WorldDef> &)> apply) { m_apply = std::move(apply); }

private:
    void addWorld();
    void removeWorld();
    void select(int row);
    void loadEditor();
    void editorChanged();
    void refreshItem(int row);
    void refreshProblem();
    void checkCertificate();
    bool checkAll();

    QList<WorldDef> m_worlds;
    QString m_tfrcPath;
    int m_current = -1;
    bool m_loading = false;
    bool m_certificateValid = false;	// found so since this world was selected
    std::function<bool(const QList<WorldDef> &)> m_apply;

    QListWidget *m_list;
    QPushButton *m_add, *m_remove;
    QWidget *m_editor;
    QLineEdit *m_name;
    QComboBox *m_type;
    QLineEdit *m_host;
    QLineEdit *m_port;
    QLineEdit *m_character;
    QLineEdit *m_password;
    QCheckBox *m_ssl;
    QCheckBox *m_verify;
    QPushButton *m_checkCertificate;
    QLabel *m_certificate;
    QCheckBox *m_passwordManager;
    QCheckBox *m_inTfrc;
    QLabel *m_problem;
    QDialogButtonBox *m_buttons;
};
