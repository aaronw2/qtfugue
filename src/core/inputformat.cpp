// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "inputformat.h"

#include <QCoreApplication>
#include <QSettings>

QString InputFormats::modeName(Mode m)
{
    switch (m) {
    case Command: return QCoreApplication::translate("InputFormats", "Command");
    case Say: return QCoreApplication::translate("InputFormats", "Say");
    case Whisper: return QCoreApplication::translate("InputFormats", "Whisper");
    case Page: return QCoreApplication::translate("InputFormats", "Page");
    case Spoof: return QCoreApplication::translate("InputFormats", "Spoof");
    case Shout: return QCoreApplication::translate("InputFormats", "Shout");
    case Ooc: return QCoreApplication::translate("InputFormats", "OOC");
    case PageMail: return QCoreApplication::translate("InputFormats", "Page mail");
    case ModeCount: break;
    }
    return QString();
}

QString InputFormats::format(Mode m) const
{
    switch (m) {
    case Say: return say;
    case Whisper: return whisper;
    case Page: return page;
    case PageMail: return pageMail;
    case Spoof: return spoof;
    case Shout: return shout;
    case Ooc: return ooc;
    default: return QStringLiteral("{text}");
    }
}

QString InputFormats::compose(Mode m, const QString &target, const QString &text) const
{
    if (m == Command || text.startsWith(QLatin1Char('/')))
        return text;
    QString out = format(m);
    // {text} last, so a {to} typed in the message stays as typed
    out.replace(QStringLiteral("{to}"), target.trimmed());
    out.replace(QStringLiteral("{text}"), text);
    return out;
}

int InputFormats::longestLine(Mode m, const QString &target, const QString &text) const
{
    int longest = 0;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines)
        longest = qMax(longest, int(compose(m, target, line).toUtf8().size()));
    return longest;
}

InputFormats InputFormats::load(QSettings &s)
{
    InputFormats f;
    s.beginGroup(QStringLiteral("input"));
    f.say = s.value(QStringLiteral("say"), f.say).toString();
    f.whisper = s.value(QStringLiteral("whisper"), f.whisper).toString();
    f.page = s.value(QStringLiteral("page"), f.page).toString();
    f.pageMail = s.value(QStringLiteral("pageMail"), f.pageMail).toString();
    f.spoof = s.value(QStringLiteral("spoof"), f.spoof).toString();
    f.shout = s.value(QStringLiteral("shout"), f.shout).toString();
    f.ooc = s.value(QStringLiteral("ooc"), f.ooc).toString();
    f.limit = qBound(16, s.value(QStringLiteral("limit"), f.limit).toInt(), 1 << 20);
    s.endGroup();
    return f;
}

void InputFormats::save(QSettings &s) const
{
    s.beginGroup(QStringLiteral("input"));
    s.setValue(QStringLiteral("say"), say);
    s.setValue(QStringLiteral("whisper"), whisper);
    s.setValue(QStringLiteral("page"), page);
    s.setValue(QStringLiteral("pageMail"), pageMail);
    s.setValue(QStringLiteral("spoof"), spoof);
    s.setValue(QStringLiteral("shout"), shout);
    s.setValue(QStringLiteral("ooc"), ooc);
    s.setValue(QStringLiteral("limit"), limit);
    s.endGroup();
}

bool InputFormats::operator==(const InputFormats &o) const
{
    return say == o.say && whisper == o.whisper && page == o.page && pageMail == o.pageMail
        && spoof == o.spoof && shout == o.shout && ooc == o.ooc && limit == o.limit;
}
