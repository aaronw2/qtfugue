// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>

class QMediaPlayer;

// Plays sound files for tf's /play and for highlight rules.  A server's text
// can cause that, so only files of the sounds folder (or QtFugue's own) are
// played, by name, and only so many at a time.  Without Qt Multimedia it beeps.
class SoundPlayer : public QObject {
    Q_OBJECT
public:
    enum { MaxPlaying = 4, MaxStarts = 8, PeriodMs = 10000, RepeatMs = 300 };

    explicit SoundPlayer(QObject *parent = nullptr);	// with the saved settings
    ~SoundPlayer() override;

    static bool builtIn();	// QtFugue was built with Qt Multimedia
    static QString defaultFolder();

    // Takes over what another QtFugue saved.
    void reload();

    QString folder() const { return m_folder; }
    void setFolder(const QString &folder);
    bool muted() const { return m_muted; }
    void setMuted(bool muted);	// stops what is playing too
    int volume() const { return m_volume; }	// 0-100
    void setVolume(int volume);
    bool onlyInBackground() const { return m_background; }	// not while QtFugue is the active window
    void setOnlyInBackground(bool on);

    // the folder's sound files, and those that come with QtFugue
    QStringList sounds() const;
    // Plays one, at a percentage of the volume.  Returns why it can't, or
    // nothing (also when it is muted or too many were played).
    QString play(const QString &name, int percent = 100);
    // the user asked to hear it: no limits
    QString preview(const QString &name, int percent = 100);
    void stop();

signals:
    void started(const QString &name);

private:
    QString find(const QString &name, QString *path) const;
    void start(const QString &path, int percent);

    QString m_folder;
    bool m_muted = false;
    bool m_background = false;
    int m_volume = 100;
    QList<QMediaPlayer *> m_playing;	// oldest first
    QElapsedTimer m_clock;
    QList<qint64> m_starts;	// when the last sounds started
    QHash<QString, qint64> m_last;	// when each one did
};
