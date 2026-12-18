// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/styledline.h"

#include <QDateTime>
#include <QFile>
#include <QList>
#include <QString>

// A world's output, kept on disk so the next run shows it again.  Each world
// has one append-only file (lines with their tf attributes and the time they
// arrived); load() returns the newest lines and trims the file when it has
// grown well past them.
class Scrollback {
public:
    explicit Scrollback(const QString &world);
    ~Scrollback();

    // where the files go (QStandardPaths::AppDataLocation/scrollback)
    static QString directory();
    // worlds with saved output, newest first
    static QStringList savedWorlds();

    QString world() const { return m_world; }
    QString fileName() const { return m_file.fileName(); }

    struct Loaded {
        QList<StyledLine> lines;
        QDateTime last;	// when the newest line arrived
    };
    Loaded load(int maxLines);
    void append(const StyledLine &line);
    void clear();	// deletes the saved output

private:
    bool openForAppend();
    QString m_world;
    QFile m_file;
};
