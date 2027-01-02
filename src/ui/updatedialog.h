// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/updates.h"

#include <QDialog>

class QLabel;
class QProcess;
class QProgressBar;
class QPushButton;
class QTextBrowser;

// A newer release: what's new in it, and a button that downloads and
// installs it in this system's way.
class UpdateDialog : public QDialog {
    Q_OBJECT
public:
    UpdateDialog(const Updates::Release &release, const Updates::Platform &platform,
                 const QVersionNumber &current, QWidget *parent = nullptr);

    // what runs a command as the administrator in place of pkexec, for the tests
    static void setAdministrator(const QString &program);

    void reject() override;

signals:
    void setupReady(const QString &program);	// to run once QtFugue has closed
    void skipped();	// don't report this release again

private:
    void install();
    void downloaded();
    void installPackages(const QStringList &paths);
    void say(const QString &text);
    void busy(bool on);
    void openPage();

    Updates::Release m_release;
    Updates::Platform m_platform;
    UpdateDownload *m_download = nullptr;
    QProcess *m_process = nullptr;	// the package tool, while it runs
    QTextBrowser *m_notes;
    QLabel *m_status;
    QProgressBar *m_progress;
    QPushButton *m_install, *m_page, *m_skip, *m_later;
};
