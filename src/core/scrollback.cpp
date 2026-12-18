// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scrollback.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr quint32 MAGIC = 0x51544653;	// "QTFS"
constexpr quint32 VERSION = 1;

// A file name for any world name: readable where it can be, unique always.
QString fileFor(const QString &world)
{
    QString safe;
    for (const QChar c : world.toLower())
        safe += (c.isLetterOrNumber() && c.unicode() < 128) || c == QLatin1Char('-') ? c
                                                                                    : QLatin1Char('_');
    const QByteArray hash =
        QCryptographicHash::hash(world.toLower().toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
    return Scrollback::directory() + QLatin1Char('/') + safe.left(40) + QLatin1Char('-')
        + QString::fromLatin1(hash) + QStringLiteral(".history");
}

// the same encoding whichever Qt 6 wrote it
void fix(QDataStream &s)
{
    s.setVersion(QDataStream::Qt_6_0);
}

void writeHeader(QDataStream &out, const QString &world)
{
    out << MAGIC << VERSION << world;
}

bool readHeader(QDataStream &in, QString *world)
{
    quint32 magic = 0, version = 0;
    in >> magic >> version >> *world;
    return in.status() == QDataStream::Ok && magic == MAGIC && version == VERSION;
}

// a line as runs of equal attributes, to keep the files small
void writeLine(QDataStream &out, const StyledLine &l, qint64 time)
{
    QList<quint32> runs;	// length, attr, length, attr, ...
    const int n = int(l.text.size());
    for (int i = 0; i < n;) {
        const quint32 a = l.attrAt(i);
        int j = i + 1;
        while (j < n && l.attrAt(j) == a)
            ++j;
        runs << quint32(j - i) << a;
        i = j;
    }
    out << time << l.text << l.lineAttr << runs;
}

bool readLine(QDataStream &in, StyledLine *l, qint64 *time)
{
    QList<quint32> runs;
    in >> *time >> l->text >> l->lineAttr >> runs;
    if (in.status() != QDataStream::Ok || runs.size() % 2)
        return false;
    l->attrs.clear();
    if (!runs.isEmpty()) {
        l->attrs.reserve(l->text.size());
        for (int i = 0; i + 1 < runs.size(); i += 2)
            for (quint32 k = 0; k < runs.at(i); ++k)
                l->attrs.append(runs.at(i + 1));
        if (l->attrs.size() != l->text.size())
            return false;
    }
    return true;
}
} // namespace

Scrollback::Scrollback(const QString &world) : m_world(world), m_file(fileFor(world)) {}

Scrollback::~Scrollback()
{
    m_file.close();
}

QString Scrollback::directory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/scrollback");
}

QStringList Scrollback::savedWorlds()
{
    QStringList worlds;
    const QFileInfoList files = QDir(directory()).entryInfoList(
        {QStringLiteral("*.history")}, QDir::Files, QDir::Time);
    for (const QFileInfo &fi : files) {
        QFile f(fi.filePath());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        QDataStream in(&f);
        fix(in);
        QString world;
        if (readHeader(in, &world) && !world.isEmpty())
            worlds << world;
    }
    return worlds;
}

Scrollback::Loaded Scrollback::load(int maxLines)
{
    Loaded result;
    m_file.close();
    QFile f(m_file.fileName());
    if (!f.open(QIODevice::ReadOnly))
        return result;
    QDataStream in(&f);
    fix(in);
    QString world;
    if (!readHeader(in, &world))
        return result;
    QList<StyledLine> lines;
    QList<qint64> times;
    qint64 total = 0;
    bool damaged = false;
    while (!in.atEnd()) {
        StyledLine l;
        qint64 t = 0;
        if (!readLine(in, &l, &t)) {
            damaged = true;	// e.g. cut short by a crash
            break;
        }
        lines.append(l);
        times.append(t);
        ++total;
        if (lines.size() > maxLines) {
            lines.removeFirst();
            times.removeFirst();
        }
    }
    f.close();
    result.lines = lines;
    if (!times.isEmpty())
        result.last = QDateTime::fromMSecsSinceEpoch(times.last());

    // rewrite when damaged or much longer than kept
    if (damaged || total > 2 * qint64(maxLines)) {
        QSaveFile out(m_file.fileName());
        if (out.open(QIODevice::WriteOnly)) {
            QDataStream s(&out);
            fix(s);
            writeHeader(s, m_world);
            for (int i = 0; i < lines.size(); ++i)
                writeLine(s, lines.at(i), times.at(i));
            out.commit();
        }
    }
    return result;
}

bool Scrollback::openForAppend()
{
    if (m_file.isOpen())
        return true;
    QDir().mkpath(directory());
    const bool fresh = !QFileInfo::exists(m_file.fileName()) || QFileInfo(m_file).size() == 0;
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append))
        return false;
    if (fresh) {
        QDataStream out(&m_file);
        fix(out);
        writeHeader(out, m_world);
    }
    return true;
}

void Scrollback::append(const StyledLine &line)
{
    if (!openForAppend())
        return;
    QDataStream out(&m_file);
    fix(out);
    writeLine(out, line, QDateTime::currentMSecsSinceEpoch());
    m_file.flush();
}

void Scrollback::clear()
{
    m_file.close();
    QFile::remove(m_file.fileName());
}
