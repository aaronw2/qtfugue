// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "highlightrule.h"

#include <QRegularExpression>
#include <QSettings>

namespace {
// tf's attribute bits with NCOLORS == 256 (engine/tf.h)
constexpr quint32 F_UNDERLINE = 0x0001, F_BOLD = 0x0004, F_FGCOLOR = 0x0040, F_BGCOLOR = 0x0080;
} // namespace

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
    for (const QChar ch : s) {
        if (ch == QLatin1Char('\\') || ch == quote)
            out += QLatin1Char('\\');
        out += ch;
    }
    out += quote;
    return out;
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

quint32 HighlightRule::attrBits() const
{
    quint32 a = 0;
    if (bold)
        a |= F_BOLD;
    if (underline)
        a |= F_UNDERLINE;
    if (foreground >= 0)
        a |= F_FGCOLOR | (quint32(foreground) << 8);
    if (background >= 0)
        a |= F_BGCOLOR | (quint32(background) << 16);
    return a;
}

QString HighlightRule::effectivePattern() const
{
    return caseInsensitive ? QStringLiteral("(?i)") + pattern : pattern;
}

QString HighlightRule::problem() const
{
    if (pattern.isEmpty())
        return QObject::tr("The pattern is empty.");
    const QRegularExpression re(effectivePattern());
    if (!re.isValid())
        return QObject::tr("The pattern isn't a valid regular expression: %1 (at character %2).")
            .arg(re.errorString())
            .arg(re.patternErrorOffset() + 1);
    if (part > re.captureCount())
        return QObject::tr("The pattern has no group %1.").arg(part);
    if (!hasStyle())
        return QObject::tr("Choose a colour, bold or underline.");
    if (world.contains(QRegularExpression(QStringLiteral("[\\s'\"\\\\]"))))
        return QObject::tr("A world name can't contain spaces, quotes or backslashes.");
    return QString();
}

bool HighlightRule::operator==(const HighlightRule &o) const
{
    return enabled == o.enabled && pattern == o.pattern && caseInsensitive == o.caseInsensitive
        && part == o.part && foreground == o.foreground && background == o.background
        && bold == o.bold && underline == o.underline && world == o.world;
}

QStringList Highlights::tfCommands(const QList<HighlightRule> &rules)
{
    QStringList cmds;
    cmds << QStringLiteral("/purge -mglob ") + macroPrefix() + QLatin1Char('*');
    const int n = int(rules.size());
    for (int i = 0; i < n; ++i) {
        const HighlightRule &r = rules.at(i);
        if (!r.enabled || !r.problem().isEmpty())
            continue;
        // -F: fall through, so the user's own triggers still run.
        // Rules higher in the list get a higher priority.
        QString def = QStringLiteral("/def -p%1 -F -q").arg(1000 + n - i);
        if (r.part == HighlightRule::WholeLine)
            def += QStringLiteral(" -a") + r.tfAttributes();
        else
            def += QStringLiteral(" -P%1").arg(r.part) + r.tfAttributes();
        if (!r.world.isEmpty())
            def += QStringLiteral(" -w") + r.world;
        def += QStringLiteral(" -mregexp -t") + tfQuote(r.effectivePattern());
        def += QLatin1Char(' ') + macroPrefix() + QString::number(i + 1);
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
        rules << r;
    }
    s.endArray();
    return rules;
}

void Highlights::save(QSettings &s, const QList<HighlightRule> &rules)
{
    s.remove(QStringLiteral("highlights"));
    s.beginWriteArray(QStringLiteral("highlights"), int(rules.size()));
    for (int i = 0; i < rules.size(); ++i) {
        const HighlightRule &r = rules.at(i);
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("enabled"), r.enabled);
        s.setValue(QStringLiteral("pattern"), r.pattern);
        s.setValue(QStringLiteral("caseInsensitive"), r.caseInsensitive);
        s.setValue(QStringLiteral("part"), r.part);
        s.setValue(QStringLiteral("foreground"), r.foreground);
        s.setValue(QStringLiteral("background"), r.background);
        s.setValue(QStringLiteral("bold"), r.bold);
        s.setValue(QStringLiteral("underline"), r.underline);
        s.setValue(QStringLiteral("world"), r.world);
    }
    s.endArray();
}
