// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "theme.h"
#include "core/paths.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QPalette>
#include <QSettings>
#include <QStyle>

#include <algorithm>

namespace {

QColor mix(const QColor &a, const QColor &b)
{
    return QColor((a.red() + b.red()) / 2, (a.green() + b.green()) / 2, (a.blue() + b.blue()) / 2);
}

struct BuiltIn {
    const char *name;
    QRgb background, foreground, link;
    QRgb ansi[16];
    bool legible, wholeWindow;
    QRgb window, windowText, input, button, selection, selectedText;
};

const BuiltIn builtIn[] = {
    // xterm's 16 colours on near-black, in the desktop's own window
    {QT_TRANSLATE_NOOP("Theme", "Classic"), 0x101010, 0xd0d0d0, 0x87d7ff,
     {0x000000, 0xcd0000, 0x00cd00, 0xcdcd00, 0x0000ee, 0xcd00cd, 0x00cdcd, 0xe5e5e5,
      0x7f7f7f, 0xff0000, 0x00ff00, 0xffff00, 0x5c5cff, 0xff00ff, 0x00ffff, 0xffffff},
     false, false, 0, 0, 0, 0, 0, 0},
    {QT_TRANSLATE_NOOP("Theme", "Dark"), 0x1a1c20, 0xd4d7dc, 0x7cc4ff,
     {0x1a1c20, 0xe05561, 0x8cc265, 0xd8b04a, 0x5a9df0, 0xc678dd, 0x45b5c4, 0xd4d7dc,
      0x7d8590, 0xff7b85, 0xa5e075, 0xffd866, 0x82b7ff, 0xde9bf2, 0x66d9e8, 0xffffff},
     true, true, 0x26292e, 0xdde0e4, 0x1e2024, 0x33373e, 0x2f6fb5, 0xffffff},
    {QT_TRANSLATE_NOOP("Theme", "Light"), 0xffffff, 0x24292f, 0x0958b3,
     {0x24292f, 0xc0202b, 0x1a7f37, 0x8a6100, 0x0958b3, 0x8238c4, 0x127582, 0x57606a,
      0x6e7781, 0xd1242f, 0x1f883d, 0x946800, 0x1f6feb, 0xa040d8, 0x15808f, 0x24292f},
     true, true, 0xf0f2f4, 0x24292f, 0xffffff, 0xe4e7eb, 0x1f6feb, 0xffffff},
    {QT_TRANSLATE_NOOP("Theme", "Solarized Dark"), 0x002b36, 0x93a1a1, 0x4aa8e8,
     {0x073642, 0xdc322f, 0x859900, 0xb58900, 0x268bd2, 0xd33682, 0x2aa198, 0xeee8d5,
      0x839496, 0xf0635f, 0xa5bb1e, 0xdcab1c, 0x4aa8e8, 0xec5fa2, 0x43c4ba, 0xfdf6e3},
     true, true, 0x073642, 0xa8b5b5, 0x002b36, 0x0d4553, 0x268bd2, 0xffffff},
    {QT_TRANSLATE_NOOP("Theme", "Solarized Light"), 0xfdf6e3, 0x52676f, 0x1a6da8,
     {0x073642, 0xdc322f, 0x859900, 0xb58900, 0x268bd2, 0xd33682, 0x2aa198, 0x586e75,
      0x657b83, 0xcb2a27, 0x6f8000, 0x9a7400, 0x1f78b8, 0xb92b70, 0x218379, 0x073642},
     true, true, 0xeee8d5, 0x475b62, 0xfdf6e3, 0xe4ddc8, 0x268bd2, 0xffffff},
    {QT_TRANSLATE_NOOP("Theme", "High Contrast"), 0x000000, 0xffffff, 0x66d9ff,
     {0x000000, 0xff6b6b, 0x5cff5c, 0xffff00, 0x8cb4ff, 0xff8cff, 0x5cffff, 0xffffff,
      0xc0c0c0, 0xff9090, 0x90ff90, 0xffff80, 0xb0ccff, 0xffb0ff, 0xa0ffff, 0xffffff},
     true, true, 0x2a2a2a, 0xffffff, 0x000000, 0x444444, 0xffff00, 0x000000},
};

Theme fromBuiltIn(const BuiltIn &b)
{
    Theme t;
    t.id = QString::fromLatin1(b.name);
    t.name = QCoreApplication::translate("Theme", b.name);
    t.background = QColor(b.background);
    t.foreground = QColor(b.foreground);
    t.link = QColor(b.link);
    for (int i = 0; i < 16; ++i)
        t.ansi[i] = QColor(b.ansi[i]);
    t.legible = b.legible;
    if (b.wholeWindow) {
        t.window = QColor(b.window);
        t.windowText = QColor(b.windowText);
        t.input = QColor(b.input);
        t.button = QColor(b.button);
        t.selection = QColor(b.selection);
        t.selectedText = QColor(b.selectedText);
    }
    return t;
}

// A file changes what it names of the built-in theme it is based on.
Theme fromFile(const QFileInfo &file)
{
    const QSettings s(file.filePath(), QSettings::IniFormat);
    const QString base = s.value(QStringLiteral("base")).toString();
    Theme t = fromBuiltIn(builtIn[1]);	// Dark
    for (const BuiltIn &b : builtIn)
        if (base.compare(QLatin1String(b.name), Qt::CaseInsensitive) == 0)
            t = fromBuiltIn(b);
    t.id = t.name = file.completeBaseName();
    auto read = [&s](const QString &key, QColor *color) {
        const QColor c(s.value(key).toString());
        if (c.isValid())	// anything else keeps the base's colour
            *color = c;
    };
    read(QStringLiteral("background"), &t.background);
    read(QStringLiteral("foreground"), &t.foreground);
    read(QStringLiteral("link"), &t.link);
    for (int i = 0; i < 16; ++i)
        read(QStringLiteral("color%1").arg(i), &t.ansi[i]);
    t.legible = s.value(QStringLiteral("legible"), t.legible).toBool();
    if (t.window.isValid()) {	// not over Classic: that window is the desktop's
        read(QStringLiteral("window"), &t.window);
        read(QStringLiteral("windowText"), &t.windowText);
        read(QStringLiteral("input"), &t.input);
        read(QStringLiteral("button"), &t.button);
        read(QStringLiteral("selection"), &t.selection);
        read(QStringLiteral("selectedText"), &t.selectedText);
    }
    return t;
}

} // namespace

QString Theme::directory()
{
    return Paths::configDir() + QStringLiteral("/themes");
}

QList<Theme> Theme::all()
{
    QList<Theme> themes;
    for (const BuiltIn &b : builtIn)
        themes << fromBuiltIn(b);
    const auto files = QDir(directory()).entryInfoList({QStringLiteral("*.theme")}, QDir::Files, QDir::Name);
    for (const QFileInfo &f : files) {
        const Theme t = fromFile(f);
        const bool taken = std::any_of(themes.cbegin(), themes.cend(), [&t](const Theme &o) {
            return o.id.compare(t.id, Qt::CaseInsensitive) == 0;
        });
        if (!taken)
            themes << t;
    }
    return themes;
}

Theme Theme::find(const QString &id)
{
    const QList<Theme> themes = all();
    for (const Theme &t : themes)
        if (t.id == id)
            return t;
    return themes.first();
}

void Theme::applyToApplication() const
{
    static QString desktopStyle;	// set while a theme is in place of it
    if (!window.isValid()) {
        if (desktopStyle.isEmpty())
            return;
        QApplication::setPalette(QPalette());
        QApplication::setStyle(desktopStyle);
        desktopStyle.clear();
        return;
    }
    if (desktopStyle.isEmpty()) {
        // the systems' own styles draw some parts in their own colours
        desktopStyle = QApplication::style()->name();
        QApplication::setStyle(QStringLiteral("Fusion"));
    }
    QPalette p(windowText, button, button.lighter(150), button.darker(150), button.darker(120),
               windowText, QColor(Qt::white), input, window);
    p.setColor(QPalette::AlternateBase, mix(input, window));
    p.setColor(QPalette::ButtonText, windowText);
    p.setColor(QPalette::ToolTipBase, button);
    p.setColor(QPalette::ToolTipText, windowText);
    p.setColor(QPalette::PlaceholderText, mix(windowText, input));
    p.setColor(QPalette::Highlight, selection);
    p.setColor(QPalette::HighlightedText, selectedText);
    p.setColor(QPalette::Link, link);
    p.setColor(QPalette::LinkVisited, link);
    const QColor faint = mix(windowText, window);
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, faint);
    p.setColor(QPalette::Disabled, QPalette::Highlight, faint);
    QApplication::setPalette(p);
}
