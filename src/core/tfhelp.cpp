// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tfhelp.h"

#include <QFile>
#include <QRegularExpression>
#include <QUrl>

static bool isHeader(const QString &line)
{
    return line.startsWith(QLatin1Char('&')) || line.startsWith(QLatin1Char('#'));
}

bool TfHelp::load(const QString &path)
{
    m_lines.clear();
    m_index.clear();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    // tf's help is ASCII with ANSI codes, and Latin-1 where it isn't
    const QString text = QString::fromLatin1(f.readAll());
    m_lines = text.split(QLatin1Char('\n'));
    for (int i = 0; i < m_lines.size(); ++i) {
        QString &l = m_lines[i];
        if (l.endsWith(QLatin1Char('\r')))
            l.chop(1);
        if (!isHeader(l) || l.size() < 2)
            continue;
        const QString name = l.mid(1);
        // the first topic of a name wins, as in tf; "/def" is also "def"
        if (!m_index.contains(name))
            m_index.insert(name, i);
        if (name.at(0).isPunct() && name.size() > 1 && !m_index.contains(name.mid(1)))
            m_index.insert(name.mid(1), i);
    }
    return !m_lines.isEmpty();
}

QString TfHelp::html(const QString &name, QString *title) const
{
    const auto it = m_index.constFind(name);
    if (it == m_index.constEnd())
        return QString();
    const bool part = m_lines.at(*it).startsWith(QLatin1Char('#'));
    // the topic's name lines: the last of its kind names it
    int i = *it;
    while (i > 0 && isHeader(m_lines.at(i - 1)))
        --i;
    QString major, minor;
    for (; i < m_lines.size() && isHeader(m_lines.at(i)); ++i)
        (m_lines.at(i).startsWith(QLatin1Char('&')) ? major : minor) = m_lines.at(i).mid(1);
    if (part) {
        // a part: named after the whole topic before it
        for (int k = *it; major.isEmpty() && k >= 0; --k)
            if (m_lines.at(k).startsWith(QLatin1Char('&')))
                major = m_lines.at(k).mid(1);
    }
    if (title)
        *title = part ? major + QStringLiteral(": ") + minor : major;

    QString out = QStringLiteral("<pre>");
    for (; i < m_lines.size(); ++i) {
        const QString &l = m_lines.at(i);
        if (l.startsWith(QLatin1Char('&')))
            break;
        if (l.startsWith(QLatin1Char('#'))) {
            if (part)
                break;
            continue;	// a part's name, inside the whole topic
        }
        out += toHtml(l) + QLatin1Char('\n');
    }
    return out + QStringLiteral("</pre>");
}

// The help's ANSI codes: bold (1, ended by 22 or 0) and underline (4/24).
QString TfHelp::toHtml(const QString &line) const
{
    static const QRegularExpression code(QStringLiteral("\x1b\\[([0-9;]*)m"));
    QString out, bold;
    bool inBold = false, inUnder = false;
    auto text = [&](const QString &t) {
        if (inBold)
            bold += t;
        else
            out += t.toHtmlEscaped();
    };
    auto endBold = [&] {
        if (!inBold)
            return;
        inBold = false;
        if (has(bold))
            out += QStringLiteral("<a href=\"topic:%1\">%2</a>")
                       .arg(QString::fromLatin1(QUrl::toPercentEncoding(bold)), bold.toHtmlEscaped());
        else
            out += QStringLiteral("<b>") + bold.toHtmlEscaped() + QStringLiteral("</b>");
        bold.clear();
    };
    int at = 0;
    for (auto m = code.globalMatch(line); m.hasNext();) {
        const auto c = m.next();
        text(line.mid(at, c.capturedStart() - at));
        at = c.capturedEnd();
        for (const QString &n : c.captured(1).split(QLatin1Char(';'))) {
            const int v = n.toInt();
            if (v == 1 && !inBold) {
                inBold = true;
            } else if (v == 22 || v == 0) {
                endBold();
                if (v == 0 && inUnder) {
                    out += QStringLiteral("</i>");
                    inUnder = false;
                }
            } else if (v == 4 && !inUnder && !inBold) {
                out += QStringLiteral("<i>");
                inUnder = true;
            } else if (v == 24 && inUnder) {
                out += QStringLiteral("</i>");
                inUnder = false;
            }
        }
    }
    text(line.mid(at));
    endBold();
    if (inUnder)
        out += QStringLiteral("</i>");
    return out;
}
