// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

// The lines typed in one tab, newest last, as tf's input history: back and
// forward through them (tf's ^P/^N and the arrow keys), and a search for
// earlier lines starting with what has been typed (tf's Esc-p/Esc-n).
// Kept on disk per world, so the next run has them.
class InputHistory {
public:
    static constexpr int Max = 500;	// lines kept

    // world: whose history; the tf tab's is "".  saved: keep it on disk.
    explicit InputHistory(const QString &world = QString(), bool saved = false);

    // a line was sent: newest last; the same line twice in a row is kept once
    void add(const QString &line);

    // The line before (back) or after (forward) the one shown.  Leaving the
    // text being typed keeps it, and forward past the newest line brings it
    // back.  False when there is nothing further.
    bool back(const QString &current, QString *out);
    bool forward(QString *out);
    // The nearest earlier (later) line starting with prefix.
    bool searchBack(const QString &prefix, const QString &current, QString *out);
    bool searchForward(const QString &prefix, QString *out);
    // back to the text being typed (after a line is sent or edited)
    void reset();
    bool browsing() const { return m_pos < m_lines.size(); }

    QStringList lines() const { return m_lines; }
    QString fileName() const { return m_file; }
    static QString directory();

private:
    void load();
    void save() const;

    QStringList m_lines;
    int m_pos = 0;	// the line shown; == size() for the text being typed
    QString m_draft;
    QString m_file;	// empty: not saved
};
