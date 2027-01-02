// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "updates.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QSysInfo>

#include <algorithm>

static const char releasesUrl[] = "https://api.github.com/repos/aaronw2/qtfugue/releases?per_page=10";
static const char filesUrl[] = "https://github.com/aaronw2/qtfugue/releases/download/";

static QUrl &source()
{
    static QUrl url;
    return url;
}

void Updates::setSource(const QUrl &url)
{
    source() = url;
}

static QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("QtFugue"));	// GitHub wants one
    r.setTransferTimeout(30000);	// this long without any data
    return r;
}

// ---- this computer ----

Updates::Platform Updates::linuxPlatform(const QByteArray &osRelease, const QString &cpu)
{
    QString id, version;
    const QStringList lines = QString::fromUtf8(osRelease).split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString name = line.section(QLatin1Char('='), 0, 0);
        QString value = line.section(QLatin1Char('='), 1).trimmed();
        value.remove(QLatin1Char('"')).remove(QLatin1Char('\''));
        if (name == QLatin1String("ID"))
            id = value;
        else if (name == QLatin1String("VERSION_ID"))
            version = value;
    }
    const bool pc = cpu == QLatin1String("x86_64"), arm = cpu == QLatin1String("arm64");
    Platform p;
    if (id == QLatin1String("debian") && (version == QLatin1String("12") || version == QLatin1String("13"))
        && (pc || arm)) {
        p.kind = Platform::Apt;
        p.build = QStringLiteral("debian-") + version + (arm ? QStringLiteral("-arm64") : QString());
    } else if (id == QLatin1String("ubuntu") && pc
               && (version == QLatin1String("24.04") || version == QLatin1String("26.04"))) {
        p.kind = Platform::Apt;
        p.build = QStringLiteral("ubuntu-") + version;
    } else if (id == QLatin1String("opensuse-tumbleweed") && pc) {
        p.kind = Platform::Zypper;
        p.build = QStringLiteral("tumbleweed");
    } else if (id == QLatin1String("fedora") && pc) {
        p.kind = Platform::Dnf;
        p.build = QStringLiteral("fedora");
    }
    return p;
}

Updates::Platform Updates::platform()
{
    Platform p;
#if defined(Q_OS_WIN)
    // Inno Setup's uninstaller: not there when it was unzipped
    if (QFile::exists(QCoreApplication::applicationDirPath() + QStringLiteral("/unins000.exe"))) {
        p.kind = Platform::WindowsSetup;
        p.build = QStringLiteral("windows-x64-setup");
    }
#elif defined(Q_OS_MACOS)
    p.kind = Platform::MacImage;
    p.build = QSysInfo::currentCpuArchitecture() == QLatin1String("arm64")
                  ? QStringLiteral("macos-apple-silicon") : QStringLiteral("macos-intel");
#elif defined(Q_OS_LINUX)
    // the packages' place; install.sh uses others
    QFile os(QStringLiteral("/etc/os-release"));
    if (QCoreApplication::applicationDirPath() != QLatin1String("/usr/bin") || !os.open(QIODevice::ReadOnly))
        return p;
    p = linuxPlatform(os.readAll(), QSysInfo::currentCpuArchitecture());
    auto succeeds = [](const QString &program, const QStringList &arguments) {
        QProcess process;
        process.start(program, arguments);
        return process.waitForFinished(5000) && process.exitStatus() == QProcess::NormalExit
            && process.exitCode() == 0;
    };
    auto installed = [&](const QString &package) {
        return p.kind == Platform::Apt
                   ? succeeds(QStringLiteral("dpkg-query"), {QStringLiteral("-s"), package})
                   : succeeds(QStringLiteral("rpm"), {QStringLiteral("-q"), package});
    };
    if (p.kind != Platform::Other && !installed(QStringLiteral("qtfugue")))
        return Platform();
    p.terminal = p.kind != Platform::Other && installed(QStringLiteral("qtfugue-tf"));
#endif
    return p;
}

QStringList Updates::installCommand(const Platform &platform, const QStringList &paths)
{
    switch (platform.kind) {
    case Platform::Apt:
        return QStringList{QStringLiteral("apt-get"), QStringLiteral("install"), QStringLiteral("-y")} + paths;
    case Platform::Zypper:
        return QStringList{QStringLiteral("zypper"), QStringLiteral("--non-interactive"), QStringLiteral("install"),
                           QStringLiteral("--allow-unsigned-rpm")} + paths;
    case Platform::Dnf:
        return QStringList{QStringLiteral("dnf"), QStringLiteral("install"), QStringLiteral("-y")} + paths;
    default:
        return {};
    }
}

// ---- releases ----

QList<Updates::Release> Updates::parse(const QByteArray &json)
{
    // v0.5.6 or v0.5.6-beta: it becomes part of file names
    static const QRegularExpression tag(QStringLiteral("\\Av(\\d+(?:\\.\\d+){1,3})(?:-[A-Za-z0-9.]+)?\\z"));
    QList<Release> out;
    const QJsonArray all = QJsonDocument::fromJson(json).array();
    for (const QJsonValue &v : all) {
        const QJsonObject o = v.toObject();
        const QString name = o.value(QLatin1String("tag_name")).toString();
        const QRegularExpressionMatch m = tag.match(name);
        if (o.value(QLatin1String("draft")).toBool() || !m.hasMatch())
            continue;
        Release r;
        r.version = QVersionNumber::fromString(m.captured(1));
        r.name = name.mid(1);
        r.notes = o.value(QLatin1String("body")).toString();
        r.page = QUrl(QStringLiteral("https://github.com/aaronw2/qtfugue/releases/tag/") + name);
        const QString from = (source().isEmpty() ? QString::fromLatin1(filesUrl) : source().toString())
                             + name + QLatin1Char('/');
        const QJsonArray files = o.value(QLatin1String("assets")).toArray();
        for (const QJsonValue &fv : files) {
            const QJsonObject fo = fv.toObject();
            File f;
            f.name = fo.value(QLatin1String("name")).toString();
            f.url = QUrl(from + f.name);	// where GitHub has them, whatever the list says
            f.size = fo.value(QLatin1String("size")).toInteger();
            const QString digest = fo.value(QLatin1String("digest")).toString();
            if (digest.startsWith(QLatin1String("sha256:")))
                f.sha256 = digest.mid(7).toLower();
            if (fo.value(QLatin1String("state")).toString() == QLatin1String("uploaded"))
                r.files << f;
        }
        out << r;
    }
    return out;
}

QList<Updates::File> Updates::filesFor(const Release &release, const Platform &platform)
{
    QStringList names;
    const QString end = QLatin1Char('-') + release.name + QLatin1Char('-') + platform.build;
    switch (platform.kind) {
    case Platform::Other:
        break;
    case Platform::WindowsSetup:
        names << QStringLiteral("QtFugue") + end + QStringLiteral(".exe");
        break;
    case Platform::MacImage:
        names << QStringLiteral("QtFugue") + end + QStringLiteral(".dmg");
        break;
    case Platform::Apt:
    case Platform::Zypper:
    case Platform::Dnf: {
        const QString type = platform.kind == Platform::Apt ? QStringLiteral(".deb") : QStringLiteral(".rpm");
        names << QStringLiteral("qtfugue") + end + type << QStringLiteral("qtfugue-common") + end + type;
        if (platform.terminal)	// it needs the same version of qtfugue-common
            names << QStringLiteral("qtfugue-tf") + end + type;
        break;
    }
    }
    QList<File> out;
    for (const QString &name : std::as_const(names)) {
        const auto f = std::find_if(release.files.begin(), release.files.end(),
                                    [&name](const File &file) { return file.name == name; });
        if (f == release.files.end() || f->sha256.size() != 64)
            return {};
        out << *f;
    }
    return out;
}

Updates::Release Updates::newest(const QList<Release> &releases, const QVersionNumber &current,
                                 const Platform &platform)
{
    Release best;
    for (const Release &r : releases)
        if (r.version > current && (best.version.isNull() || r.version > best.version)
            && (platform.kind == Platform::Other || !filesFor(r, platform).isEmpty()))
            best = r;
    return best;
}

QString Updates::whatsNew(const QString &notes, const QVersionNumber &current)
{
    // docs/release-notes.md: a line "**New in 0.5.6:**", then a list
    static const QRegularExpression heading(QStringLiteral("\\A\\*\\*New in (\\d+(?:\\.\\d+)+):?\\*\\*\\s*\\z"));
    static const QRegularExpression item(QStringLiteral("\\A(?:[-*] |\\s|\\z)"));
    QString out;
    bool wanted = false;
    const QStringList lines = notes.split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        const QRegularExpressionMatch m = heading.match(line);
        if (m.hasMatch())
            wanted = QVersionNumber::fromString(m.captured(1)) > current;
        else if (!item.match(line).hasMatch())
            wanted = false;	// the list is over
        if (wanted)
            out += line + QLatin1Char('\n');
    }
    return out.trimmed().isEmpty() ? notes : out.trimmed();
}

// ---- asking GitHub ----

void UpdateCheck::start()
{
    m_error.clear();
    m_releases.clear();
    const QUrl url = source().isEmpty() ? QUrl(QLatin1String(releasesUrl))
                                        : source().resolved(QUrl(QStringLiteral("releases")));
    QNetworkReply *reply = m_network.get(request(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_error = reply->errorString();
        } else {
            m_releases = Updates::parse(reply->readAll());
            if (m_releases.isEmpty())
                m_error = tr("GitHub's answer had no releases in it.");
        }
        emit finished();
    });
}

// ---- downloading ----

void UpdateDownload::start(const QList<Updates::File> &files, const QString &directory)
{
    m_files = files;
    m_directory = directory;
    m_paths.clear();
    m_done = m_total = 0;
    for (const Updates::File &f : files)
        m_total += f.size;
    if (!QDir().mkpath(directory)) {
        finish(tr("Couldn't make the folder %1.").arg(QDir::toNativeSeparators(directory)));
        return;
    }
    next();
}

void UpdateDownload::next()
{
    if (m_files.isEmpty()) {
        finish(QString());
        return;
    }
    const Updates::File file = m_files.takeFirst();
    m_out = std::make_unique<QSaveFile>(m_directory + QLatin1Char('/') + file.name);
    m_hash.reset();
    if (!m_out->open(QIODevice::WriteOnly)) {
        finish(tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(m_out->fileName()), m_out->errorString()));
        return;
    }
    QNetworkReply *reply = m_network.get(request(file.url));
    auto take = [this, reply] {
        const QByteArray data = reply->readAll();
        m_hash.addData(data);
        m_out->write(data);	// a failure shows at commit()
    };
    connect(reply, &QNetworkReply::readyRead, this, take);
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64) {
        emit progress(m_done + got, m_total);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, take] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            finish(reply->errorString());
            return;
        }
        take();
        if (QString::fromLatin1(m_hash.result().toHex()) != file.sha256) {
            finish(tr("%1 doesn't match its checksum, so it was thrown away.").arg(file.name));
            return;
        }
        if (!m_out->commit()) {
            finish(tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(m_out->fileName()), m_out->errorString()));
            return;
        }
        m_paths << m_out->fileName();
        m_done += file.size;
        next();
    });
}

void UpdateDownload::finish(const QString &error)
{
    m_out.reset();	// what wasn't committed is removed
    m_error = error;
    emit finished();
}
