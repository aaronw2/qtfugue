// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QUrl>

// Web links in a line of text: http://, https:// and www. addresses.
namespace Links {
struct Link {
    int start = 0;	// in the text
    int length = 0;
    QUrl url;	// what opens; www. addresses get http://
};

// Punctuation that ends a sentence isn't part of a link, and a closing
// bracket only is when the link opened one: "(see https://x.org/a_(b))."
QList<Link> find(const QString &text);

// The links QtFugue opens: web pages only, never files or scripts.
bool isWeb(const QUrl &url);
} // namespace Links
