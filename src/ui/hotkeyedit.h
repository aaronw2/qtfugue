// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QList>
#include <QString>

// Press a key to choose it, for a command button or a macro: one key with
// its modifiers.  The number pad's digits and signs are told apart from the
// main keyboard's.
class HotKeyEdit : public QKeySequenceEdit {
    Q_OBJECT
public:
    // a key already in use, and by what
    struct Used {
        QKeySequence key;
        QString by;
        // a button's or macro's: only in the way of others for the same
        // world, or all worlds (empty).  A world's own goes before those.
        bool ofWorld = false;
        QString world{};
    };

    explicit HotKeyEdit(QWidget *parent = nullptr);

    // A key as settings hold it ("Ctrl+F5"), and back.
    static QKeySequence fromSetting(const QString &text)
    {
        return QKeySequence(text, QKeySequence::PortableText);
    }
    static QString toSetting(const QKeySequence &key) { return key.toString(QKeySequence::PortableText); }
    static bool isKeypadCharacter(QKeyCombination key);
    // what keeps <key> from being used for something of <world>, or empty
    static QString problem(const QKeySequence &key, const QList<Used> &used,
                           const QString &world = QString());

protected:
    void keyPressEvent(QKeyEvent *event) override;
};
