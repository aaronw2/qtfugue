// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "commandmacro.h"

#include "highlightrule.h"

#include <QSettings>
#include <QTimer>

#include <cmath>

QStringList CommandMacro::commandList() const
{
    QString all = commands;
    all.replace(QStringLiteral("%;"), QStringLiteral("\n"));
    QStringList out;
    const QStringList lines = all.split(QLatin1Char('\n'));
    for (const QString &l : lines)
        if (!l.trimmed().isEmpty())
            out << l.trimmed();
    return out;
}

QStringList CommandMacro::stopWordList() const
{
    QStringList out;
    const QStringList lines = stopWords.split(QLatin1Char('\n'));
    for (const QString &l : lines)
        if (!l.trimmed().isEmpty())
            out << l.trimmed();
    return out;
}

bool CommandMacro::operator==(const CommandMacro &o) const
{
    return name == o.name && commands == o.commands && delay == o.delay
           && stopWords == o.stopWords && regex == o.regex && onButtonBar == o.onButtonBar && key == o.key
           && world == o.world;
}

QList<CommandMacro> CommandMacros::load(QSettings &s)
{
    QList<CommandMacro> macros;
    const int n = s.beginReadArray(QStringLiteral("macros"));
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        CommandMacro m;
        m.name = s.value(QStringLiteral("name")).toString();
        m.commands = s.value(QStringLiteral("commands")).toString();
        m.delay = qBound(MinDelay, s.value(QStringLiteral("delay"), 1.0).toDouble(), MaxDelay);
        m.stopWords = s.value(QStringLiteral("stopWords")).toString();
        m.regex = s.value(QStringLiteral("regex"), false).toBool();
        m.onButtonBar = s.value(QStringLiteral("onButtonBar"), false).toBool();
        m.key = s.value(QStringLiteral("key")).toString();
        m.world = s.value(QStringLiteral("world")).toString();
        if (!m.name.isEmpty())
            macros << m;
    }
    s.endArray();
    return macros;
}

void CommandMacros::save(QSettings &s, const QList<CommandMacro> &macros)
{
    s.remove(QStringLiteral("macros"));
    s.beginWriteArray(QStringLiteral("macros"), int(macros.size()));
    for (int i = 0; i < macros.size(); ++i) {
        const CommandMacro &m = macros.at(i);
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("name"), m.name);
        s.setValue(QStringLiteral("commands"), m.commands);
        s.setValue(QStringLiteral("delay"), m.delay);
        s.setValue(QStringLiteral("stopWords"), m.stopWords);
        s.setValue(QStringLiteral("regex"), m.regex);
        s.setValue(QStringLiteral("onButtonBar"), m.onButtonBar);
        if (!m.key.isEmpty())
            s.setValue(QStringLiteral("key"), m.key);
        if (!m.world.isEmpty())
            s.setValue(QStringLiteral("world"), m.world);
    }
    s.endArray();
}

QString CommandMacros::problem(const QList<CommandMacro> &macros, int index)
{
    const CommandMacro &m = macros.at(index);
    if (m.name.trimmed().isEmpty())
        return QObject::tr("The macro has no name.");
    // two worlds' macros may have the same name: they are never seen together
    auto together = [&m](const CommandMacro &o) {
        return m.world.isEmpty() || o.world.isEmpty() || m.world.compare(o.world, Qt::CaseInsensitive) == 0;
    };
    for (int i = 0; i < macros.size(); ++i)
        if (i != index && together(macros.at(i)) && macros.at(i).name.trimmed().compare(m.name.trimmed(), Qt::CaseInsensitive) == 0)
            return QObject::tr("Another macro is called %1.").arg(m.name.trimmed());
    if (m.commandList().isEmpty())
        return QObject::tr("The macro has no commands.");
    return StopWords(m.stopWordList(), m.regex).error();
}

// ---- stop words ----

StopWords::StopWords(const QStringList &words, bool regex)
{
    for (const QString &w : words) {
        QRegularExpression re;
        if (regex) {
            re = Highlights::tfRegex(w);
        } else {
            // a whole word: no letter, digit or _ just before or after it
            re = QRegularExpression(QStringLiteral("(?<!\\w)") + QRegularExpression::escape(w)
                                        + QStringLiteral("(?!\\w)"),
                                    QRegularExpression::CaseInsensitiveOption
                                        | QRegularExpression::UseUnicodePropertiesOption);
        }
        if (!re.isValid()) {
            if (m_error.isEmpty())
                m_error = QObject::tr("%1 isn't a valid regular expression: %2 (at character %3).")
                              .arg(w, re.errorString())
                              .arg(re.patternErrorOffset() + 1);
            continue;
        }
        m_res << re;
    }
}

QString StopWords::match(const QString &line) const
{
    for (const QRegularExpression &re : m_res) {
        const QRegularExpressionMatch m = re.match(line);
        if (m.hasMatch())
            return m.captured(0).isEmpty() ? QStringLiteral("") : m.captured(0);
    }
    return QString();
}

// ---- a run ----

MacroRun::MacroRun(const CommandMacro &macro, const QString &world,
                   std::function<void(const QString &)> send, QObject *parent)
    : QObject(parent), m_macro(macro), m_world(world), m_send(std::move(send)),
      m_commands(macro.commandList()), m_stop(macro.stopWordList(), macro.regex),
      m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(int(std::lround(qBound(CommandMacros::MinDelay, macro.delay,
                                                CommandMacros::MaxDelay) * 1000)));
    connect(m_timer, &QTimer::timeout, this, &MacroRun::step);
}

void MacroRun::start()
{
    if (m_running)
        return;
    m_running = true;
    m_next = 0;
    step();
}

void MacroRun::step()
{
    if (!m_running)
        return;
    if (m_next >= m_commands.size()) {
        finish(Done);
        return;
    }
    m_send(m_commands.at(m_next++));
    m_timer->start();	// the next command, or the last watch
}

void MacroRun::stop()
{
    finish(Stopped);
}

void MacroRun::lineArrived(const QString &text)
{
    if (!m_running)
        return;
    const QString seen = m_stop.match(text);
    if (!seen.isNull())
        finish(StopWordSeen, seen);
}

void MacroRun::disconnected()
{
    finish(Disconnected);
}

void MacroRun::finish(Outcome outcome, const QString &seen)
{
    if (!m_running)
        return;
    m_running = false;
    m_timer->stop();
    emit finished(outcome, seen);
}
