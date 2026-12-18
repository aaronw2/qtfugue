// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tfstyle.h"

#include <QFontDatabase>
#include <QStringDecoder>

namespace {
// tf's attribute bits with NCOLORS == 256 (engine/tf.h)
constexpr quint32 F_UNDERLINE = 0x0001;
constexpr quint32 F_REVERSE = 0x0002;
constexpr quint32 F_BOLD = 0x0004;
constexpr quint32 F_FGCOLOR = 0x0040;
constexpr quint32 F_BGCOLOR = 0x0080;
constexpr quint32 F_FGCOLORMASK = 0x0000ff00;
constexpr int FGCOLORSHIFT = 8;
constexpr quint32 F_BGCOLORMASK = 0x00ff0000;
constexpr int BGCOLORSHIFT = 16;
constexpr quint32 F_VISIBLE = F_UNDERLINE | F_REVERSE | F_BOLD | F_FGCOLOR | F_BGCOLOR
    | F_FGCOLORMASK | F_BGCOLORMASK;
} // namespace

TfStyle::TfStyle()
    : m_fg(0xd0, 0xd0, 0xd0), m_bg(0x10, 0x10, 0x10)
{
    // xterm's defaults for the 16 ANSI colours
    static const QRgb ansi[16] = {
        0x000000, 0xcd0000, 0x00cd00, 0xcdcd00, 0x0000ee, 0xcd00cd, 0x00cdcd, 0xe5e5e5,
        0x7f7f7f, 0xff0000, 0x00ff00, 0xffff00, 0x5c5cff, 0xff00ff, 0x00ffff, 0xffffff,
    };
    for (int i = 0; i < 16; ++i)
        m_palette[i] = QColor(ansi[i]);
    // 6x6x6 colour cube: tf's rgbRGB colours
    static const int level[6] = {0x00, 0x5f, 0x87, 0xaf, 0xd7, 0xff};
    for (int r = 0; r < 6; ++r)
        for (int g = 0; g < 6; ++g)
            for (int b = 0; b < 6; ++b)
                m_palette[16 + 36 * r + 6 * g + b] = QColor(level[r], level[g], level[b]);
    // grey ramp: tf's grayN colours
    for (int i = 0; i < 24; ++i) {
        const int v = 8 + 10 * i;
        m_palette[232 + i] = QColor(v, v, v);
    }
    m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
}

QColor TfStyle::color(int index) const
{
    return (index >= 0 && index < 256) ? m_palette[index] : m_fg;
}

int TfStyle::nearest(const QColor &c) const
{
    int best = 0;
    long bestDist = -1;
    for (int i = 0; i < 256; ++i) {
        const long dr = m_palette[i].red() - c.red(), dg = m_palette[i].green() - c.green(),
                   db = m_palette[i].blue() - c.blue();
        const long d = 2 * dr * dr + 4 * dg * dg + 3 * db * db;
        if (bestDist < 0 || d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return best;
}

QTextCharFormat TfStyle::format(quint32 attr) const
{
    QTextCharFormat f;
    QColor fg = m_fg, bg;
    if (attr & F_FGCOLOR)
        fg = color(int((attr & F_FGCOLORMASK) >> FGCOLORSHIFT));
    if (attr & F_BGCOLOR)
        bg = color(int((attr & F_BGCOLORMASK) >> BGCOLORSHIFT));
    if (attr & F_REVERSE) {
        const QColor oldFg = fg;
        fg = bg.isValid() ? bg : m_bg;
        bg = oldFg;
    }
    f.setForeground(fg);
    if (bg.isValid())
        f.setBackground(bg);
    if (attr & F_BOLD)
        f.setFontWeight(QFont::Bold);
    if (attr & F_UNDERLINE)
        f.setFontUnderline(true);
    return f;
}

QString TfStyle::decode(const QByteArray &bytes)
{
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString s = utf8.decode(bytes);
    if (!utf8.hasError())
        return s;
    return QString::fromLatin1(bytes);
}

QVector<TfStyle::Run> TfStyle::runs(const StyledLine &line) const
{
    QVector<Run> out;
    const int n = line.text.size();
    int start = 0;
    while (start < n) {
        const quint32 a = line.attrAt(start) & F_VISIBLE;
        int end = start + 1;
        while (end < n && (line.attrAt(end) & F_VISIBLE) == a)
            ++end;
        out.append({decode(line.text.mid(start, end - start)), a});
        start = end;
    }
    return out;
}

QString TfStyle::html(const StyledLine &line) const
{
    QString html;
    const auto all = runs(line);
    for (const auto &run : all) {
        const QTextCharFormat f = format(run.attr);
        QString style = QStringLiteral("color:%1;").arg(f.foreground().color().name());
        if (f.background().style() != Qt::NoBrush)
            style += QStringLiteral("background-color:%1;").arg(f.background().color().name());
        if (f.fontWeight() == QFont::Bold)
            style += QStringLiteral("font-weight:bold;");
        if (f.fontUnderline())
            style += QStringLiteral("text-decoration:underline;");
        html += QStringLiteral("<span style=\"%1\">%2</span>")
                    .arg(style, run.text.toHtmlEscaped().replace(QLatin1Char(' '),
                                                                QStringLiteral("&nbsp;")));
    }
    return html;
}
