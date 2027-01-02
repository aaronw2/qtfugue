// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "hotkeyedit.h"

#include <QAction>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSignalBlocker>

HotKeyEdit::HotKeyEdit(QWidget *parent) : QKeySequenceEdit(parent)
{
    setClearButtonEnabled(true);
    // its cross doesn't take the key away by itself
    if (auto *field = findChild<QLineEdit *>())
        for (QAction *cross : field->findChildren<QAction *>())
            connect(cross, &QAction::triggered, this, &QKeySequenceEdit::clear);
    setToolTip(tr("Click here and press the key or keys together, such as F5 or %1")
                   .arg(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L).toString(QKeySequence::NativeText)));
}

// Only characters: on macOS the arrow keys count as the keypad's too.
bool HotKeyEdit::isKeypadCharacter(QKeyCombination key)
{
    return (key.keyboardModifiers() & Qt::KeypadModifier) && key.key() > Qt::Key_Space
        && key.key() < Qt::Key_AsciiTilde;
}

void HotKeyEdit::keyPressEvent(QKeyEvent *event)
{
    // QKeySequenceEdit would drop "keypad"
    if (isKeypadCharacter(event->keyCombination())) {
        setKeySequence(QKeySequence(event->keyCombination()));
        return;
    }
    QKeySequenceEdit::keyPressEvent(event);
    // it waits a while for up to four keys in a row: take the first at once
    const QKeySequence got = keySequence();
    if (got.isEmpty())
        return;
    {
        const QSignalBlocker quiet(this);
        clear();
    }
    setKeySequence(QKeySequence(got[0]));
}

QString HotKeyEdit::problem(const QKeySequence &key, const QList<Used> &used, const QString &world)
{
    if (key.isEmpty())
        return QString();
    const QString name = key.toString(QKeySequence::NativeText);
    const QKeyCombination k = key[0];
    // alone, only function keys and the like aren't for typing and moving
    if (!(k.keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        && k.key() < Qt::Key_F1 && !isKeypadCharacter(k))
#ifdef Q_OS_MACOS
        return tr("%1 is for typing. Add Command or Control, or use a function key or the number pad.").arg(name);
#else
        return tr("%1 is for typing. Add Ctrl or Alt, or use a function key or the number pad.").arg(name);
#endif
    for (const Used &u : used)
        if (u.key == key && (!u.ofWorld || u.world.compare(world, Qt::CaseInsensitive) == 0))
            return tr("%1 is already used for %2.").arg(name, u.by);
    return QString();
}
