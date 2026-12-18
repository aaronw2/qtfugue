// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "passwordstore.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>

#if QTFUGUE_KEYCHAIN
#include <qt6keychain/keychain.h>
#endif

namespace {

#if QTFUGUE_KEYCHAIN
const QString Service = QStringLiteral("QtFugue");

QString key(const QString &world)
{
    return QStringLiteral("world:") + world.toLower();
}

// runs a job to its end
void run(QKeychain::Job *job)
{
    job->setAutoDelete(false);
    QEventLoop loop;
    QObject::connect(job, &QKeychain::Job::finished, &loop, &QEventLoop::quit);
    job->start();
    loop.exec();
}
#endif

QString tr(const char *s)
{
    return QCoreApplication::translate("PasswordStore", s);
}

} // namespace

bool PasswordStore::available()
{
    return QTFUGUE_KEYCHAIN;
}

QString PasswordStore::name()
{
#if defined(Q_OS_MACOS)
    return tr("the Keychain");
#elif defined(Q_OS_WIN)
    return tr("the Windows Credential Manager");
#else
    return tr("the password manager (Secret Service)");
#endif
}

bool PasswordStore::read(const QString &world, Credentials *out, QString *error)
{
    error->clear();
#if QTFUGUE_KEYCHAIN
    QKeychain::ReadPasswordJob job(Service);
    job.setKey(key(world));
    run(&job);
    if (job.error() == QKeychain::EntryNotFound)
        return false;
    if (job.error() != QKeychain::NoError) {
        *error = job.errorString();
        return false;
    }
    const QJsonObject o = QJsonDocument::fromJson(job.textData().toUtf8()).object();
    out->character = o.value(QLatin1String("character")).toString();
    out->password = o.value(QLatin1String("password")).toString();
    return true;
#else
    Q_UNUSED(world)
    Q_UNUSED(out)
    return false;
#endif
}

bool PasswordStore::write(const QString &world, const Credentials &c, QString *error)
{
    error->clear();
#if QTFUGUE_KEYCHAIN
    QKeychain::WritePasswordJob job(Service);
    job.setKey(key(world));
    QJsonObject o;
    o.insert(QLatin1String("character"), c.character);
    o.insert(QLatin1String("password"), c.password);
    job.setTextData(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    run(&job);
    if (job.error() != QKeychain::NoError) {
        *error = job.errorString();
        return false;
    }
    return true;
#else
    Q_UNUSED(world)
    Q_UNUSED(c)
    *error = tr("QtFugue was built without a password manager.");
    return false;
#endif
}

bool PasswordStore::remove(const QString &world, QString *error)
{
    error->clear();
#if QTFUGUE_KEYCHAIN
    QKeychain::DeletePasswordJob job(Service);
    job.setKey(key(world));
    run(&job);
    if (job.error() != QKeychain::NoError && job.error() != QKeychain::EntryNotFound) {
        *error = job.errorString();
        return false;
    }
    return true;
#else
    Q_UNUSED(world)
    return true;
#endif
}
