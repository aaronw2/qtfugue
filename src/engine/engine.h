// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "styledline.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

class QThread;
class EngineWorker;

// The GUI's handle on TinyFugue's engine.  The engine (tf's C code) runs in a
// thread of its own; this object lives in the GUI thread, and every signal
// arrives there.  Only one Engine can exist: tf's engine is full of globals.
class Engine : public QObject {
    Q_OBJECT
public:
    enum WorldEvent { Connecting, Connected, Disconnected, Foreground, Defined, Undefined };
    Q_ENUM(WorldEvent)

    explicit Engine(QObject *parent = nullptr);
    ~Engine() override;

    // Start tf: it loads stdlib.tf from libDir, then ~/.tfrc (unless
    // configFile is given; "" loads none).
    // configFile: null for ~/.tfrc, "" for none.  autoConnect: connect to the
    // first world defined, as tf does without -n.
    void start(const QString &libDir, const QString &configFile = QString(),
               bool autoConnect = true);
    bool isRunning() const;

    // A line typed in <world>'s tab ("" = tf's own tab), run as if typed in
    // tf with that world in the foreground.
    // a line as if typed in <world>'s tab ("" = tf's): it runs with that
    // world foreground, so plain text goes to it
    void sendLine(const QString &world, const QString &line);
    // QtFugue's own tf command: the foreground world stays as it is
    void runCommand(const QString &line);
    // <world>'s tab is shown: it becomes tf's foreground world (the status
    // line's @world); "" for tf's tab
    void setForeground(const QString &world);

    // The output's size in character cells (for NAWS), and the status row's
    // width; tf takes them on its next pass.
    void setScreenSize(int columns, int lines, int statusColumns = 0);

    // Whether text typed, or sent for the user (commands, buttons, macros,
    // stored characters and passwords), goes to servers as UTF-8.  Off
    // (the default), it goes as Latin-1: servers such as Fuzzball MUCK drop
    // some bytes of UTF-8 characters.  Text from servers is read as UTF-8
    // when it is valid UTF-8, and as Latin-1 otherwise, either way.
    void setUtf8(bool on);
    bool utf8() const;

    // Worlds (lower-case names) whose server certificate must be valid for
    // an SSL connection; others are connected to whatever the certificate.
    // trusted: the SHA-256 fingerprint (lower-case hex) of a certificate the
    // user trusts for a world although it isn't valid.
    void setCertificateChecks(const QSet<QString> &worlds, const QHash<QString, QString> &trusted = {});

    // Characters and passwords QtFugue keeps, by lower-case world name: tf
    // uses them in place of the world's own when it connects.  Kept in
    // memory only, and never typed into tf (whose history would keep them).
    struct Credentials {
        QString character, password;
    };
    void setCredentials(const QHash<QString, Credentials> &credentials);

    // Stop the command that /sh is running, if any.
    void stopShell();

    // Ask tf to quit (/quit -y); finished() follows.
    void quit();

signals:
    void lineReceived(const QString &world, const StyledLine &line);
    void promptChanged(const QString &world, const StyledLine &prompt);
    void worldEvent(const QString &world, Engine::WorldEvent event);
    void bell();
    // /play: a file of the sounds folder, and a percentage of the volume
    void playSound(const QString &name, int percent);
    void stopSounds();
    // /sh started a command, or it ended; tf waits for it in between
    void shellRunning(bool running);
    // row <row> of tf's status line, which has <rows> rows (0: none)
    void statusChanged(int row, int rows, const StyledLine &line);
    void finished(int exitCode);

private:
    QThread *m_thread = nullptr;
    EngineWorker *m_worker = nullptr;
};
