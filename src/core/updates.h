// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSaveFile>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVersionNumber>

#include <memory>

// Newer releases of QtFugue on GitHub: finding them, and getting the files
// this computer needs.
namespace Updates {

struct File {
    QString name;
    QUrl url;
    QString sha256;	// as GitHub reckoned it, in hexadecimal
    qint64 size = 0;
};

struct Release {
    QVersionNumber version;	// 0.5.6
    QString name;	// 0.5.6-beta, as in its files' names
    QString notes;	// Markdown
    QUrl page;
    QList<File> files;
};

// How this QtFugue was installed, and so how a release is.
struct Platform {
    enum Kind {
        Other,	// built here, unzipped, or unknown: the release's page is shown
        WindowsSetup,	// by the setup program
        MacImage,	// from a disk image
        Apt, Zypper, Dnf	// from a Linux distribution's packages
    };
    Kind kind = Other;
    QString build;	// how its files' names end, as debian-13-arm64
    bool terminal = false;	// the Linux package of the terminal program is there too

    bool isPackages() const { return kind == Apt || kind == Zypper || kind == Dnf; }
};
Platform platform();
// The same from an /etc/os-release and Qt's name of the processor
Platform linuxPlatform(const QByteArray &osRelease, const QString &cpu);

// GitHub's list of releases, drafts and unknown tags left out
QList<Release> parse(const QByteArray &json);
// Those of its files to install; empty when it hasn't got them all (they are
// added one system at a time), or GitHub gave no checksum
QList<File> filesFor(const Release &release, const Platform &platform);
// The newest release after <current> that can be installed here; one with an
// empty version when there is none
Release newest(const QList<Release> &releases, const QVersionNumber &current, const Platform &platform);
// The parts of the notes for versions after <current>, or all of them
QString whatsNew(const QString &notes, const QVersionNumber &current);
// The command that installs Linux packages, to be run as the administrator
QStringList installCommand(const Platform &platform, const QStringList &paths);

// another server in place of GitHub, for the tests
void setSource(const QUrl &url);

} // namespace Updates

// Asks GitHub for the releases.
class UpdateCheck : public QObject {
    Q_OBJECT
public:
    explicit UpdateCheck(QObject *parent = nullptr) : QObject(parent) {}
    void start();
    QString errorString() const { return m_error; }	// empty: it worked
    const QList<Updates::Release> &releases() const { return m_releases; }

signals:
    void finished();

private:
    QNetworkAccessManager m_network;
    QString m_error;
    QList<Updates::Release> m_releases;
};

// Downloads files one after another into a folder, each checked against its
// checksum before it gets its name.  Deleting this stops it.
class UpdateDownload : public QObject {
    Q_OBJECT
public:
    explicit UpdateDownload(QObject *parent = nullptr) : QObject(parent) {}
    void start(const QList<Updates::File> &files, const QString &directory);
    QString errorString() const { return m_error; }	// empty: it worked
    QStringList paths() const { return m_paths; }

signals:
    void progress(qint64 done, qint64 total);	// bytes, of all the files
    void finished();

private:
    void next();
    void finish(const QString &error);

    QNetworkAccessManager m_network;
    QList<Updates::File> m_files;
    QString m_directory;
    QStringList m_paths;
    QString m_error;
    std::unique_ptr<QSaveFile> m_out;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    qint64 m_done = 0, m_total = 0;	// of the files before this one; of all
};
