// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "highlightrule.h"

#include "attrbits.h"

#include <QRegularExpression>
#include <QSettings>

QString Highlights::tfColorName(int c)
{
    static const char *const ansi[16] = {
        "black", "red", "green", "yellow", "blue", "magenta", "cyan", "white",
        "gray", "brightred", "brightgreen", "brightyellow", "brightblue", "brightmagenta",
        "brightcyan", "brightwhite",
    };
    if (c < 0 || c > 255)
        return QString();
    if (c < 16)
        return QString::fromLatin1(ansi[c]);
    if (c < 232) {
        const int i = c - 16;
        return QStringLiteral("rgb%1%2%3").arg(i / 36).arg(i / 6 % 6).arg(i % 6);
    }
    return QStringLiteral("gray%1").arg(c - 232);
}

QString Highlights::tfQuote(const QString &s, QChar quote)
{
    QString out;
    out.reserve(s.size() + 2);
    out += quote;
    // tf's stringliteral() reads only \\ and \<quote> as escapes and keeps any
    // other backslash, so escape just where it would misread: a quote, and
    // a backslash before a quote, a backslash or the closing quote.
    for (int i = 0; i < s.size(); ++i) {
        const QChar ch = s.at(i);
        if (ch == quote) {
            out += QLatin1Char('\\');
        } else if (ch == QLatin1Char('\\')) {
            const bool last = i + 1 == s.size();
            if (last || s.at(i + 1) == quote || s.at(i + 1) == QLatin1Char('\\'))
                out += QLatin1Char('\\');
        }
        out += ch;
    }
    out += quote;
    return out;
}

bool Highlights::isSoundName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral(
        "\\A[A-Za-z0-9_][A-Za-z0-9 _.,()+'-]*\\.(?i:wav|mp3|ogg|oga|opus|flac|m4a|aiff?)\\z"));
    return name.size() <= 200 && re.match(name).hasMatch();
}

QString Highlights::playCommand(const HighlightRule &r)
{
    QString c = QStringLiteral("/play ");
    if (r.soundVolume != 100)
        c += QStringLiteral("-v%1 ").arg(r.soundVolume);
    return c + r.sound;
}

QString Highlights::macroPrefix()
{
    return QStringLiteral("qtfugue_hl_");
}

QString HighlightRule::tfAttributes() const
{
    QString a;
    if (bold)
        a += QLatin1Char('B');
    if (underline)
        a += QLatin1Char('u');
    if (foreground >= 0)
        a += QLatin1Char('C') + Highlights::tfColorName(foreground);
    if (background >= 0) {
        if (foreground >= 0)
            a += QLatin1Char(',');
        a += QStringLiteral("Cbg") + Highlights::tfColorName(background);
    }
    return a;
}

quint64 HighlightRule::attrBits() const
{
    quint64 a = 0;
    if (bold)
        a |= F_BOLD;
    if (underline)
        a |= F_UNDERLINE;
    if (foreground >= 0)
        a |= fgcolor2attr(foreground);
    if (background >= 0)
        a |= bgcolor2attr(background);
    return a;
}

bool Highlights::tfCaseSensitive(const QString &pattern)
{
    for (int i = 0; i < pattern.size(); ++i) {
        if (pattern.at(i) == QLatin1Char('\\'))
            ++i;
        else if (pattern.at(i).isUpper())
            return true;
    }
    return false;
}

QRegularExpression Highlights::tfRegex(const QString &effective)
{
    // as tf compiles them (engine/qt/tfregex.cpp): caseless unless there's a
    // capital letter, DOTALL, and $ only at the very end; that last one is
    // left out here, since it only matters before a final newline and the
    // lines tried here have none.
    QRegularExpression::PatternOptions o = QRegularExpression::DotMatchesEverythingOption;
    if (!tfCaseSensitive(effective))
        o |= QRegularExpression::CaseInsensitiveOption;
    return QRegularExpression(effective, o);
}

QString HighlightRule::effectivePattern() const
{
    const bool sensitive = Highlights::tfCaseSensitive(pattern);
    if (caseInsensitive && sensitive)
        return QStringLiteral("(?i)") + pattern;
    if (!caseInsensitive && !sensitive) {
        // only worth saying when there is a letter for case to matter to
        for (int i = 0; i < pattern.size(); ++i) {
            if (pattern.at(i) == QLatin1Char('\\'))
                ++i;	// \d, \s, \w...: not letters to match
            else if (pattern.at(i).isLower())
                return QStringLiteral("(?-i)") + pattern;
        }
    }
    return pattern;
}

QString HighlightRule::problem() const
{
    if (pattern.isEmpty())
        return QObject::tr("The pattern is empty.");
    const QRegularExpression re = Highlights::tfRegex(effectivePattern());
    if (!re.isValid())
        return QObject::tr("The pattern isn't a valid regular expression: %1 (at character %2).")
            .arg(re.errorString())
            .arg(re.patternErrorOffset() + 1);
    if (part > re.captureCount())
        return QObject::tr("The pattern has no group %1.").arg(part);
    if (!hasStyle() && sound.isEmpty())
        return QObject::tr("Choose a colour, bold, underline or a sound.");
    if (!sound.isEmpty() && !Highlights::isSoundName(sound))
        return QObject::tr("The sound's name can have only letters, digits, spaces and _.,()+'- in it.");
    if (world.contains(QRegularExpression(QStringLiteral("[\\s'\"\\\\]"))))
        return QObject::tr("A world name can't contain spaces, quotes or backslashes.");
    return QString();
}

HighlightRule HighlightRule::forText(const QString &text)
{
    HighlightRule r;
    for (const QChar ch : text) {
        // just what a regular expression reads as special, so the pattern
        // stays easy to read in the Highlights dialog
        if (QStringLiteral("\\^$.|?*+()[]{}").contains(ch))
            r.pattern += QLatin1Char('\\');
        r.pattern += ch;
    }
    // \b only where there is a word to end
    auto wordChar = [](QChar ch) { return ch.isLetterOrNumber() || ch == QLatin1Char('_'); };
    if (!text.isEmpty() && wordChar(text.front()))
        r.pattern.prepend(QStringLiteral("\\b"));
    if (!text.isEmpty() && wordChar(text.back()))
        r.pattern += QStringLiteral("\\b");
    r.caseInsensitive = true;
    r.foreground = 11;	// brightyellow, as the dialog's new rules
    return r;
}

bool HighlightRule::sameRule(const HighlightRule &o) const
{
    return enabled == o.enabled && pattern == o.pattern && caseInsensitive == o.caseInsensitive
        && part == o.part && foreground == o.foreground && background == o.background
        && bold == o.bold && underline == o.underline && world == o.world
        && priority == o.priority && sound == o.sound
        && soundVolume == o.soundVolume;
}

bool HighlightRule::operator==(const HighlightRule &o) const
{
    return sameRule(o) && inTfrc == o.inTfrc && tfrcLine == o.tfrcLine && tfrcText == o.tfrcText;
}

QStringList Highlights::tfCommands(const QList<HighlightRule> &rules)
{
    QStringList cmds;
    cmds << QStringLiteral("/purge -mglob ") + macroPrefix() + QLatin1Char('*');
    const int n = int(rules.size());
    for (int i = 0; i < n; ++i) {
        const HighlightRule &r = rules.at(i);
        if (r.inTfrc || !r.enabled || !r.problem().isEmpty())
            continue;
        // -F: fall through, so the user's own triggers still run
        QString def = QStringLiteral("/def -p%1 -F -q").arg(r.priority);
        if (!r.hasStyle())
            ;	// only a sound
        else if (r.part == HighlightRule::WholeLine)
            def += QStringLiteral(" -a") + r.tfAttributes();
        else
            def += QStringLiteral(" -P%1").arg(r.part) + r.tfAttributes();
        if (!r.world.isEmpty())
            def += QStringLiteral(" -w") + r.world;
        def += QStringLiteral(" -mregexp -t") + tfQuote(r.effectivePattern());
        def += QLatin1Char(' ') + macroPrefix() + QString::number(i + 1);
        if (!r.sound.isEmpty())
            def += QStringLiteral(" = ") + playCommand(r);
        cmds << def;
    }
    return cmds;
}

QList<HighlightRule> Highlights::load(QSettings &s)
{
    QList<HighlightRule> rules;
    const int n = s.beginReadArray(QStringLiteral("highlights"));
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        HighlightRule r;
        r.enabled = s.value(QStringLiteral("enabled"), true).toBool();
        r.pattern = s.value(QStringLiteral("pattern")).toString();
        r.caseInsensitive = s.value(QStringLiteral("caseInsensitive"), false).toBool();
        r.part = qBound(-1, s.value(QStringLiteral("part"), 0).toInt(), 9);
        r.foreground = qBound(-1, s.value(QStringLiteral("foreground"), -1).toInt(), 255);
        r.background = qBound(-1, s.value(QStringLiteral("background"), -1).toInt(), 255);
        r.bold = s.value(QStringLiteral("bold"), false).toBool();
        r.underline = s.value(QStringLiteral("underline"), false).toBool();
        r.world = s.value(QStringLiteral("world")).toString();
        r.sound = s.value(QStringLiteral("sound")).toString();
        r.soundVolume = qBound(1, s.value(QStringLiteral("soundVolume"), 100).toInt(), 100);
        r.priority = s.value(QStringLiteral("priority"), 10).toInt();
        rules << r;
    }
    s.endArray();
    return rules;
}

void Highlights::save(QSettings &s, const QList<HighlightRule> &rules)
{
    s.remove(QStringLiteral("highlights"));
    QList<HighlightRule> mine;	// rules in the .tfrc are saved there
    for (const HighlightRule &r : rules)
        if (!r.inTfrc)
            mine << r;
    s.beginWriteArray(QStringLiteral("highlights"), int(mine.size()));
    for (int i = 0; i < mine.size(); ++i) {
        const HighlightRule &r = mine.at(i);
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("priority"), r.priority);
        s.setValue(QStringLiteral("enabled"), r.enabled);
        s.setValue(QStringLiteral("pattern"), r.pattern);
        s.setValue(QStringLiteral("caseInsensitive"), r.caseInsensitive);
        s.setValue(QStringLiteral("part"), r.part);
        s.setValue(QStringLiteral("foreground"), r.foreground);
        s.setValue(QStringLiteral("background"), r.background);
        s.setValue(QStringLiteral("bold"), r.bold);
        s.setValue(QStringLiteral("underline"), r.underline);
        s.setValue(QStringLiteral("world"), r.world);
        if (!r.sound.isEmpty()) {
            s.setValue(QStringLiteral("sound"), r.sound);
            s.setValue(QStringLiteral("soundVolume"), r.soundVolume);
        }
    }
    s.endArray();
}
