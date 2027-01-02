// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <functional>

class QSettings;
class QTimer;

// Commands sent to a world one at a time, a pause apart, that stop early
// when one of their stop words shows up in the world's output (a friend's
// name, say).
struct CommandMacro {
    QString name;
    QString commands;	// one per line, or separated by %; as in tf
    double delay = 1.0;	// seconds between commands
    QString stopWords;	// one per line
    bool regex = false;	// stop words are regular expressions (tf's), not words
    bool onButtonBar = false;
    QString key;	// that runs it, as QKeySequence's PortableText
    QString world;	// empty: for every world

    QStringList commandList() const;
    QStringList stopWordList() const;
    bool operator==(const CommandMacro &o) const;
};

namespace CommandMacros {
constexpr double MinDelay = 0.1;
constexpr double MaxDelay = 3600;
QList<CommandMacro> load(QSettings &settings);
void save(QSettings &settings, const QList<CommandMacro> &macros);
// what keeps macro <index> from being used, or empty
QString problem(const QList<CommandMacro> &macros, int index);
} // namespace CommandMacros

// A macro's stop words, ready to look for in lines of output.  Words match
// whole words in any case; regular expressions match as tf's do (case is
// ignored unless the expression has a capital letter).
class StopWords {
public:
    StopWords(const QStringList &words, bool regex);
    // the first one that is invalid, and why; empty when all are fine
    QString error() const { return m_error; }
    bool isEmpty() const { return m_res.isEmpty(); }
    // the text in <line> that matched a stop word, or a null string
    QString match(const QString &line) const;

private:
    QList<QRegularExpression> m_res;
    QString m_error;
};

// One run of a macro against one world.  The first command goes at once;
// each after a pause.  After the last, it watches for one more pause, so a
// stop word the last command brings is still caught.
class MacroRun : public QObject {
    Q_OBJECT
public:
    enum Outcome { Done, StopWordSeen, Stopped, Disconnected };
    Q_ENUM(Outcome)

    MacroRun(const CommandMacro &macro, const QString &world,
             std::function<void(const QString &)> send, QObject *parent = nullptr);

    const CommandMacro &macro() const { return m_macro; }
    QString world() const { return m_world; }
    int sent() const { return m_next; }
    int total() const { return int(m_commands.size()); }
    bool isRunning() const { return m_running; }

    void start();
    void stop();	// by the user
    void lineArrived(const QString &text);
    void disconnected();

signals:
    // seen: the text that matched, for StopWordSeen
    void finished(MacroRun::Outcome outcome, const QString &seen);

private:
    void step();
    void finish(Outcome outcome, const QString &seen = QString());

    CommandMacro m_macro;
    QString m_world;
    std::function<void(const QString &)> m_send;
    QStringList m_commands;
    StopWords m_stop;
    QTimer *m_timer;
    int m_next = 0;
    bool m_running = false;
};
