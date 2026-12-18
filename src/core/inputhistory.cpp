// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "inputhistory.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr quint32 MAGIC = 0x51544649;	// "QTFI"
constexpr quint32 VERSION = 1;
}

QString InputHistory::directory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/input-history");
}

InputHistory::InputHistory(const QString &world, bool saved)
{
    if (saved) {
        const QString key = world.isEmpty() ? QStringLiteral("(tf)") : world.toLower();
        QString safe;
        for (const QChar c : key)
            safe += (c.isLetterOrNumber() && c.unicode() < 128) ? c : QLatin1Char('_');
        const QByteArray hash =
            QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
        m_file = directory() + QLatin1Char('/') + safe.left(40) + QLatin1Char('-')
            + QString::fromLatin1(hash) + QStringLiteral(".history");
        load();
    }
    m_pos = int(m_lines.size());
}

void InputHistory::load()
{
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly))
        return;
    QDataStream in(&f);
    in.setVersion(QDataStream::Qt_6_0);
    quint32 magic = 0, version = 0;
    QStringList lines;
    in >> magic >> version >> lines;
    if (in.status() == QDataStream::Ok && magic == MAGIC && version == VERSION)
        m_lines = lines.mid(qMax(0, int(lines.size()) - Max));
}

void InputHistory::save() const
{
    if (m_file.isEmpty())
        return;
    QDir().mkpath(directory());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly))
        return;
    // what's typed can be private: readable by the user only
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    QDataStream out(&f);
    out.setVersion(QDataStream::Qt_6_0);
    out << MAGIC << VERSION << m_lines;
    f.commit();
}

void InputHistory::add(const QString &line)
{
    if (!line.isEmpty() && (m_lines.isEmpty() || m_lines.last() != line)) {
        m_lines.append(line);
        while (m_lines.size() > Max)
            m_lines.removeFirst();
        save();
    }
    reset();
}

void InputHistory::reset()
{
    m_pos = int(m_lines.size());
    m_draft.clear();
}

bool InputHistory::back(const QString &current, QString *out)
{
    if (m_pos <= 0)
        return false;
    if (m_pos == m_lines.size())
        m_draft = current;
    *out = m_lines.at(--m_pos);
    return true;
}

bool InputHistory::forward(QString *out)
{
    if (m_pos >= m_lines.size())
        return false;
    ++m_pos;
    *out = m_pos == m_lines.size() ? m_draft : m_lines.at(m_pos);
    return true;
}

bool InputHistory::searchBack(const QString &prefix, const QString &current, QString *out)
{
    for (int i = m_pos - 1; i >= 0; --i) {
        if (m_lines.at(i).startsWith(prefix) && m_lines.at(i) != current) {
            if (m_pos == m_lines.size())
                m_draft = current;
            m_pos = i;
            *out = m_lines.at(i);
            return true;
        }
    }
    return false;
}

bool InputHistory::searchForward(const QString &prefix, QString *out)
{
    for (int i = m_pos + 1; i < m_lines.size(); ++i) {
        if (m_lines.at(i).startsWith(prefix)) {
            m_pos = i;
            *out = m_lines.at(i);
            return true;
        }
    }
    if (m_pos < m_lines.size()) {	// past the newest: what was being typed
        m_pos = int(m_lines.size());
        *out = m_draft;
        return true;
    }
    return false;
}
