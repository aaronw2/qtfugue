// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "soundplayer.h"

#include "core/highlightrule.h"
#include "core/paths.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#if QTFUGUE_SOUND
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QUrl>
#endif

SoundPlayer::SoundPlayer(QObject *parent) : QObject(parent)
{
    reload();
    m_clock.start();
}

void SoundPlayer::reload()
{
    AppSettings s;
    m_folder = s.value(QStringLiteral("sound/folder")).toString();
    if (m_folder.isEmpty())
        m_folder = defaultFolder();
    m_muted = s.value(QStringLiteral("sound/muted"), false).toBool();
    m_background = s.value(QStringLiteral("sound/background"), false).toBool();
    m_volume = qBound(0, s.value(QStringLiteral("sound/volume"), 100).toInt(), 100);
    if (m_muted)
        stop();
}

SoundPlayer::~SoundPlayer()
{
    stop();
}

bool SoundPlayer::builtIn()
{
    return QTFUGUE_SOUND;
}

QString SoundPlayer::defaultFolder()
{
    return Paths::configDir() + QStringLiteral("/sounds");
}

void SoundPlayer::setFolder(const QString &folder)
{
    m_folder = folder;
    AppSettings().setValue(QStringLiteral("sound/folder"), folder);
}

void SoundPlayer::setMuted(bool muted)
{
    if (muted == m_muted)
        return;	// nothing to save, as after reload()
    m_muted = muted;
    AppSettings().setValue(QStringLiteral("sound/muted"), muted);
    if (muted)
        stop();
}

void SoundPlayer::setVolume(int volume)
{
    m_volume = qBound(0, volume, 100);
    AppSettings().setValue(QStringLiteral("sound/volume"), m_volume);
}

void SoundPlayer::setOnlyInBackground(bool on)
{
    if (on == m_background)
        return;
    m_background = on;
    AppSettings().setValue(QStringLiteral("sound/background"), on);
}

QStringList SoundPlayer::sounds() const
{
    QStringList names = QDir(m_folder).entryList(QDir::Files, QDir::Name | QDir::IgnoreCase);
    names += QDir(QStringLiteral(":/sounds")).entryList(QDir::Files);
    names.removeIf([](const QString &n) { return !Highlights::isSoundName(n); });
    names.sort(Qt::CaseInsensitive);
    names.removeDuplicates();
    return names;
}

QString SoundPlayer::find(const QString &name, QString *path) const
{
    // tf has checked this too: no folders, and only sound files
    if (name.isEmpty() || name.startsWith(QLatin1Char('.')) || name.contains(QLatin1Char('/'))
        || name.contains(QLatin1Char('\\')) || name.contains(QLatin1Char(':')))
        return tr("%1 isn't the name of a file in the sounds folder.").arg(name);
    *path = QDir(m_folder).filePath(name);
    if (!QFileInfo(*path).isFile())
        *path = QStringLiteral(":/sounds/") + name;	// one of QtFugue's own?
    if (!QFileInfo(*path).isFile())
        return tr("There is no sound %1 in %2.").arg(name, QDir::toNativeSeparators(m_folder));
    return QString();
}

QString SoundPlayer::play(const QString &name, int percent)
{
    QString path;
    const QString problem = find(name, &path);
    if (!problem.isEmpty())
        return problem;
    if (m_muted || (m_background && QApplication::applicationState() == Qt::ApplicationActive))
        return QString();
    const qint64 now = m_clock.elapsed();
    while (!m_starts.isEmpty() && now - m_starts.first() >= PeriodMs)
        m_starts.removeFirst();
    if (m_starts.size() >= MaxStarts)
        return QString();
    const auto last = m_last.constFind(name);
    if (last != m_last.constEnd() && now - *last < RepeatMs)
        return QString();
    start(path, percent);
    // the first one takes a moment, to open the sound device: count from here
    m_starts << m_clock.elapsed();
    m_last.insert(name, m_clock.elapsed());
    emit started(name);
    return QString();
}

QString SoundPlayer::preview(const QString &name, int percent)
{
    QString path;
    const QString problem = find(name, &path);
    if (problem.isEmpty()) {
        stop();
        start(path, percent);
    }
    return problem;
}

#if QTFUGUE_SOUND

void SoundPlayer::start(const QString &path, int percent)
{
    while (m_playing.size() >= MaxPlaying)
        m_playing.takeFirst()->deleteLater();	// stops it
    auto *player = new QMediaPlayer(this);
    auto *output = new QAudioOutput(player);
    const float level = float(m_volume) / 100 * float(qBound(0, percent, 100)) / 100;
    output->setVolume(level * level);	// as loudness is heard, nearly
    player->setAudioOutput(output);
    m_playing << player;
    auto finished = [this, player] {
        if (m_playing.removeOne(player))
            player->deleteLater();
    };
    connect(player, &QMediaPlayer::mediaStatusChanged, this, [finished](QMediaPlayer::MediaStatus s) {
        if (s == QMediaPlayer::EndOfMedia || s == QMediaPlayer::InvalidMedia)
            finished();
    });
    connect(player, &QMediaPlayer::errorOccurred, this, finished);
    player->setSource(path.startsWith(QLatin1Char(':')) ? QUrl(QStringLiteral("qrc") + path)
                                                        : QUrl::fromLocalFile(path));
    player->play();
}

void SoundPlayer::stop()
{
    const QList<QMediaPlayer *> playing = m_playing;
    m_playing.clear();
    for (QMediaPlayer *p : playing) {
        p->stop();
        p->deleteLater();
    }
}

#else

void SoundPlayer::start(const QString &, int)
{
    QApplication::beep();
}

void SoundPlayer::stop()
{
}

#endif
