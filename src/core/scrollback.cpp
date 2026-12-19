// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "scrollback.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <limits>

namespace {
constexpr quint32 MAGIC = 0x51544653;	// "QTFS"
constexpr quint32 VERSION = 2;	// 2: 64-bit attributes and 24-bit colours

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

// the file's version (1 or 2), or 0 when it isn't a scrollback file
quint32 readHeader(QDataStream &in, QString *world)
{
    quint32 magic = 0, version = 0;
    in >> magic >> version >> *world;
    if (in.status() != QDataStream::Ok || magic != MAGIC || version < 1 || version > VERSION)
        return 0;
    return version;
}

// a line as runs of equal attributes, to keep the files small
void writeLine(QDataStream &out, const StyledLine &l, qint64 time)
{
    QList<quint64> runs;	// length, attr, length, attr, ...
    const int n = int(l.text.size());
    for (int i = 0; i < n;) {
        const quint64 a = l.attrAt(i);
        int j = i + 1;
        while (j < n && l.attrAt(j) == a)
            ++j;
        runs << quint64(j - i) << a;
        i = j;
    }
    out << time << l.text << l.lineAttr << runs << QList<QRgb>(l.colors.begin(), l.colors.end());
}

bool readLine(QDataStream &in, quint32 version, StyledLine *l, qint64 *time)
{
    QList<quint64> runs;
    l->colors.clear();
    if (version == 1) {	// 32-bit attributes, no 24-bit colours
        QList<quint32> runs32;
        quint32 lineAttr = 0;
        in >> *time >> l->text >> lineAttr >> runs32;
        l->lineAttr = lineAttr;
        runs = QList<quint64>(runs32.begin(), runs32.end());
    } else {
        QList<QRgb> colors;
        in >> *time >> l->text >> l->lineAttr >> runs >> colors;
        l->colors = QVector<QRgb>(colors.begin(), colors.end());
    }
    if (in.status() != QDataStream::Ok || runs.size() % 2)
        return false;
    l->attrs.clear();
    if (!runs.isEmpty()) {
        l->attrs.reserve(l->text.size());
        for (int i = 0; i + 1 < runs.size(); i += 2)
            for (quint64 k = 0; k < runs.at(i) && k <= quint64(l->text.size()); ++k)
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
    const quint32 version = readHeader(in, &world);
    if (!version)
        return result;
    QList<StyledLine> lines;
    QList<qint64> times;
    qint64 total = 0;
    bool damaged = false;
    while (!in.atEnd()) {
        StyledLine l;
        qint64 t = 0;
        if (!readLine(in, version, &l, &t)) {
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

    // rewrite when damaged, much longer than kept, or in an older format
    if (damaged || total > 2 * qint64(maxLines) || version != VERSION) {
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
    if (!fresh) {	// an older format is converted before anything is added
        QFile f(m_file.fileName());
        QString world;
        quint32 version = 0;
        if (f.open(QIODevice::ReadOnly)) {
            QDataStream in(&f);
            fix(in);
            version = readHeader(in, &world);
            f.close();	// Windows doesn't replace an open file
        }
        if (version && version != VERSION)
            load(std::numeric_limits<int>::max());
    }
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
