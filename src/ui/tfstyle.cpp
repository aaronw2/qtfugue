// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tfstyle.h"

#include "attrbits.h"

#include <QFontDatabase>
#include <QStringDecoder>

#include <cmath>

namespace {
// what changes how text looks (engine/attrbits.h)
constexpr quint64 F_VISIBLE = F_SIMPLE | F_COLORS;

// kept in each format, for restyled(): tf's attributes, and the line's
// 24-bit colours where they use them
enum { AttrProperty = QTextFormat::UserProperty + 1, ForegroundProperty, BackgroundProperty };

// WCAG's relative luminance and contrast ratio
double luminance(const QColor &c)
{
    auto part = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * part(c.redF()) + 0.7152 * part(c.greenF()) + 0.0722 * part(c.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double x = luminance(a), y = luminance(b);
    return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
}
} // namespace

TfStyle::TfStyle()
{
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
    setTheme(Theme::find(QString()));
}

void TfStyle::setTheme(const Theme &theme)
{
    m_theme = theme.id;
    m_fg = theme.foreground;
    m_bg = theme.background;
    m_link = theme.link;
    m_legible = theme.legible;
    for (int i = 0; i < 16; ++i)
        m_palette[i] = theme.ansi[i];
    // shown in the window, not the output
    m_warning = theme.window.isValid() ? legible(m_palette[1], theme.input) : m_palette[1];
}

// c, or when it can't be read on that background (and the theme minds), as
// much darker or lighter as it takes
QColor TfStyle::legible(const QColor &c, const QColor &on) const
{
    constexpr double Enough = 4.5;
    if (!m_legible || contrast(c, on) >= Enough)
        return c;
    const int end = luminance(on) > 0.18 ? 0 : 255;
    QColor out = c;
    for (int i = 1; i <= 10 && contrast(out, on) < Enough; ++i)
        out = QColor(c.red() + (end - c.red()) * i / 10, c.green() + (end - c.green()) * i / 10,
                     c.blue() + (end - c.blue()) * i / 10);
    return out;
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

QColor TfStyle::color(int index, const QVector<QRgb> &lineColors) const
{
    if (index >= 256) {
        const int i = index - 256;
        return i < lineColors.size() ? QColor::fromRgb(lineColors.at(i)) : m_fg;
    }
    return color(index);
}

QTextCharFormat TfStyle::format(quint64 attr, const QVector<QRgb> &lineColors) const
{
    const int fg = attr & F_FGCOLOR ? attr2fgcolor(attr) : -1;
    const int bg = attr & F_BGCOLOR ? attr2bgcolor(attr) : -1;
    QTextCharFormat f = build(attr, fg >= 0 ? color(fg, lineColors) : QColor(),
                              bg >= 0 ? color(bg, lineColors) : QColor());
    if (attr & F_VISIBLE)
        f.setProperty(AttrProperty, qulonglong(attr & F_VISIBLE));
    if (fg >= 256)
        f.setProperty(ForegroundProperty, color(fg, lineColors));
    if (bg >= 256)
        f.setProperty(BackgroundProperty, color(bg, lineColors));
    return f;
}

QTextCharFormat TfStyle::restyled(const QTextCharFormat &old) const
{
    const quint64 attr = old.property(AttrProperty).toULongLong();
    const int fg = attr & F_FGCOLOR ? attr2fgcolor(attr) : -1;
    const int bg = attr & F_BGCOLOR ? attr2bgcolor(attr) : -1;
    QTextCharFormat f = build(attr,
                              fg >= 256 ? old.colorProperty(ForegroundProperty)
                                        : fg >= 0 ? color(fg) : QColor(),
                              bg >= 256 ? old.colorProperty(BackgroundProperty)
                                        : bg >= 0 ? color(bg) : QColor());
    for (int p : {int(AttrProperty), int(ForegroundProperty), int(BackgroundProperty)})
        if (old.hasProperty(p))
            f.setProperty(p, old.property(p));
    return f;
}

// fg, bg: invalid for the theme's own
QTextCharFormat TfStyle::build(quint64 attr, QColor fg, QColor bg) const
{
    QTextCharFormat f;
    if (!fg.isValid())
        fg = bg.isValid() ? legible(m_fg, bg) : m_fg;
    else if (!bg.isValid())
        fg = legible(fg, m_bg);
    // both from the server: they were chosen to go together
    if (attr & F_REVERSE) {
        const QColor oldFg = fg;
        fg = bg.isValid() ? bg : m_bg;
        bg = oldFg;
    }
    if (attr & F_DIM) {	// faint: halfway to the background
        const QColor under = bg.isValid() ? bg : m_bg;
        fg = QColor((fg.red() + under.red()) / 2, (fg.green() + under.green()) / 2,
                    (fg.blue() + under.blue()) / 2);
    }
    f.setForeground(fg);
    if (bg.isValid())
        f.setBackground(bg);
    if (attr & F_BOLD)
        f.setFontWeight(QFont::Bold);
    if (attr & F_ITALIC)
        f.setFontItalic(true);
    if (attr & F_UNDERLINE)
        f.setFontUnderline(true);
    if (attr & F_STRIKE)
        f.setFontStrikeOut(true);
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
        const quint64 a = line.attrAt(start) & F_VISIBLE;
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
        const QTextCharFormat f = format(run.attr, line.colors);
        QString style = QStringLiteral("color:%1;").arg(f.foreground().color().name());
        if (f.background().style() != Qt::NoBrush)
            style += QStringLiteral("background-color:%1;").arg(f.background().color().name());
        if (f.fontWeight() == QFont::Bold)
            style += QStringLiteral("font-weight:bold;");
        if (f.fontItalic())
            style += QStringLiteral("font-style:italic;");
        if (f.fontUnderline() || f.fontStrikeOut())
            style += QStringLiteral("text-decoration:%1;")
                         .arg(QStringList{f.fontUnderline() ? QStringLiteral("underline") : QString(),
                                          f.fontStrikeOut() ? QStringLiteral("line-through") : QString()}
                                  .join(QLatin1Char(' '))
                                  .trimmed());
        html += QStringLiteral("<span style=\"%1\">%2</span>")
                    .arg(style, run.text.toHtmlEscaped().replace(QLatin1Char(' '),
                                                                QStringLiteral("&nbsp;")));
    }
    return html;
}
