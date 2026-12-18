// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

// tf's help file (tf-lib/tf-help), read as /help reads it: a topic starts
// at its "&name" line (a whole topic) or "#name" line (a part of one, such
// as one variable), and "/def" can be asked for as "def".
class TfHelp {
public:
    bool load(const QString &path);
    bool has(const QString &name) const { return m_index.contains(name); }
    // The topic as HTML, in <pre> as tf lays it out: bold words that name a
    // topic are links to "topic:<name>".  Empty when there's no such topic;
    // title gets the topic's name as tf shows it.
    QString html(const QString &name, QString *title = nullptr) const;

private:
    QString toHtml(const QString &line) const;
    QStringList m_lines;
    QHash<QString, int> m_index;	// name -> its line
};
