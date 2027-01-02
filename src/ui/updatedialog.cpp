// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "updatedialog.h"

#include "core/links.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>

static QString &administrator()
{
    static QString program;
    return program;
}

void UpdateDialog::setAdministrator(const QString &program)
{
    administrator() = program;
}

UpdateDialog::UpdateDialog(const Updates::Release &release, const Updates::Platform &platform,
                           const QVersionNumber &current, QWidget *parent)
    : QDialog(parent), m_release(release), m_platform(platform)
{
    setWindowTitle(tr("New Release"));
    auto *intro = new QLabel(tr("QtFugue %1 is out. You have %2. What's new:")
                                 .arg(release.name, current.toString()));
    intro->setTextFormat(Qt::PlainText);
    intro->setWordWrap(true);
    m_notes = new QTextBrowser;
    m_notes->setObjectName(QStringLiteral("whatsNew"));
    m_notes->setAccessibleName(tr("What's new"));
    m_notes->setOpenLinks(false);
    m_notes->document()->setMarkdown(Updates::whatsNew(release.notes, current),
                                     QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub)
                                         | QTextDocument::MarkdownNoHTML);
    connect(m_notes, &QTextBrowser::anchorClicked, this, [](const QUrl &url) {
        if (Links::isWeb(url))
            QDesktopServices::openUrl(url);
    });
    m_status = new QLabel;
    m_status->setObjectName(QStringLiteral("status"));
    m_status->setTextFormat(Qt::PlainText);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);	// it may be a command
    m_progress = new QProgressBar;
    m_progress->setVisible(false);

    auto *buttons = new QDialogButtonBox;
    m_install = new QPushButton(platform.kind == Updates::Platform::MacImage
                                    ? tr("&Download and Open") : tr("&Download and Install"), this);
    m_install->setObjectName(QStringLiteral("install"));
    if (platform.kind == Updates::Platform::Other)
        m_install->hide();	// and not in the box: older Qt shows all that are in it
    else
        buttons->addButton(m_install, QDialogButtonBox::ActionRole);
    m_page = buttons->addButton(tr("&Release Page"), QDialogButtonBox::ActionRole);
    m_page->setObjectName(QStringLiteral("releasePage"));
    m_page->setToolTip(release.page.toString());
    m_skip = buttons->addButton(tr("&Skip This Release"), QDialogButtonBox::ActionRole);
    m_skip->setObjectName(QStringLiteral("skip"));
    m_skip->setToolTip(tr("Don't tell me about this one again"));
    m_later = buttons->addButton(tr("&Later"), QDialogButtonBox::RejectRole);
    m_later->setObjectName(QStringLiteral("later"));

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addWidget(m_notes, 1);
    layout->addWidget(m_status);
    layout->addWidget(m_progress);
    layout->addWidget(buttons);
    // it may appear while someone types: Enter and Space mustn't install
    m_later->setDefault(true);
    m_later->setFocus();
    if (platform.kind == Updates::Platform::Other)
        say(tr("QtFugue can't install this by itself here, as it wasn't installed by its setup "
               "program or from its packages. The release page has the files."));
    else
        say(QString());

    connect(m_install, &QPushButton::clicked, this, &UpdateDialog::install);
    connect(m_page, &QPushButton::clicked, this, &UpdateDialog::openPage);
    connect(m_skip, &QPushButton::clicked, this, [this] {
        emit skipped();
        reject();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    resize(600, 440);
}

void UpdateDialog::say(const QString &text)
{
    m_status->setText(text);
    m_status->setVisible(!text.isEmpty());
}

void UpdateDialog::busy(bool on)
{
    m_progress->setVisible(on);
    m_install->setEnabled(!on);
    m_skip->setEnabled(!on);
}

void UpdateDialog::openPage()
{
    if (!QDesktopServices::openUrl(m_release.page))
        say(tr("Couldn't open %1 in a web browser.").arg(m_release.page.toString()));
}

// Closing it stops a download, but never the package tool halfway.
void UpdateDialog::reject()
{
    if (!m_process)
        QDialog::reject();
}

void UpdateDialog::install()
{
    // a Mac's disk image is the user's to open again or delete
    const bool keep = m_platform.kind == Updates::Platform::MacImage;
    const QString directory =
        keep ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
             : QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/release");
    if (!keep)
        QDir(directory).removeRecursively();	// an earlier one's
    busy(true);
    m_later->setText(tr("Cancel"));
    say(tr("Downloading..."));
    delete m_download;
    m_download = new UpdateDownload(this);
    connect(m_download, &UpdateDownload::progress, this, [this](qint64 done, qint64 total) {
        m_progress->setRange(0, 1000);
        m_progress->setValue(total > 0 ? int(qBound(qint64(0), done * 1000 / total, qint64(1000))) : 0);
    });
    connect(m_download, &UpdateDownload::finished, this, &UpdateDialog::downloaded);
    m_progress->setRange(0, 0);
    m_download->start(Updates::filesFor(m_release, m_platform), directory);
}

void UpdateDialog::downloaded()
{
    m_later->setText(tr("&Later"));
    const QString error = m_download->errorString();
    const QStringList paths = m_download->paths();
    if (!error.isEmpty() || paths.isEmpty()) {
        busy(false);
        say(tr("The download failed: %1").arg(error));
        return;
    }
    if (m_platform.isPackages()) {
        installPackages(paths);
        return;
    }
    busy(false);
    if (m_platform.kind == Updates::Platform::WindowsSetup) {
        say(tr("Downloaded. QtFugue closes, then its setup program starts."));
        emit setupReady(paths.first());
        return;
    }
    m_install->setEnabled(false);
    m_later->setText(tr("&Close"));
    if (QDesktopServices::openUrl(QUrl::fromLocalFile(paths.first())))
        say(tr("The disk image is open. Quit QtFugue, then drag the new one to Applications and "
               "choose Replace."));
    else
        say(tr("Couldn't open %1. Open it yourself, quit QtFugue, then drag the new one to "
               "Applications.").arg(paths.first()));
}

void UpdateDialog::installPackages(const QStringList &paths)
{
    QStringList command = Updates::installCommand(m_platform, paths);
    const QString byHand = tr("To install it yourself, run this in a terminal:\nsudo %1")
                               .arg(command.join(QLatin1Char(' ')));
    const QString admin = administrator().isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("pkexec"))
                                                    : administrator();
    if (admin.isEmpty()) {
        busy(false);
        say(tr("Downloaded.") + QLatin1Char(' ') + byHand);
        return;
    }
    m_progress->setRange(0, 0);
    m_later->setEnabled(false);
    say(tr("Installing... Your system may ask for an administrator's password."));
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->setStandardInputFile(QProcess::nullDevice());	// nobody to answer it
    auto done = [this, byHand](bool worked, const QString &why) {
        m_process->deleteLater();
        m_process = nullptr;
        m_later->setEnabled(true);
        busy(false);
        if (worked) {
            m_install->setEnabled(false);
            m_skip->setEnabled(false);
            m_later->setText(tr("&Close"));
            say(tr("QtFugue %1 is installed. Quit QtFugue and start it again to use it.").arg(m_release.name));
        } else {
            say(why + QLatin1Char('\n') + byHand);
        }
    };
    connect(m_process, &QProcess::errorOccurred, this, [this, done](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            done(false, tr("It couldn't be installed: %1").arg(m_process->errorString()));
    });
    connect(m_process, &QProcess::finished, this, [this, done](int code, QProcess::ExitStatus status) {
        const QString output = QString::fromLocal8Bit(m_process->readAll()).trimmed();
        if (status == QProcess::NormalExit && code == 0)
            done(true, QString());
        else if (code == 126 || code == 127)	// pkexec's own: no password given, or not allowed
            done(false, tr("It wasn't installed: the administrator's password wasn't given."));
        else
            done(false, tr("It couldn't be installed:\n%1").arg(output.right(600)));
    });
    m_process->start(admin, command);
}
