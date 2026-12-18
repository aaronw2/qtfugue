// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/styledline.h"

#include <QLineEdit>
#include <QStringList>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class TfStyle;

// The input line: Enter sends, Up/Down walk this tab's history.
class InputLine : public QLineEdit {
    Q_OBJECT
public:
    explicit InputLine(QWidget *parent = nullptr);

signals:
    void submitted(const QString &line);
    void pageKey(int key);	// Page Up/Down, for the output view

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    QStringList m_history;
    int m_pos = 0;	// index into m_history; == size() for the line being typed
    QString m_draft;
};

// One tab: a world's output, its prompt, and where to type.
// world() is "" for tf's own tab.
class WorldTab : public QWidget {
    Q_OBJECT
public:
    enum State { NotConnected, Connecting, Connected };

    WorldTab(const QString &world, const TfStyle *style, QWidget *parent = nullptr);

    QString world() const { return m_world; }
    State state() const { return m_state; }
    void setState(State state) { m_state = state; }

    void appendLine(const StyledLine &line);
    void setPrompt(const StyledLine &prompt);
    void clearOutput();
    void focusInput();
    void applyStyle();
    QPlainTextEdit *output() const { return m_output; }

    // Character cells that fit in the output view.
    QSize cells() const;

signals:
    void lineEntered(const QString &world, const QString &line);

private:
    void scrollPage(int key);

    QString m_world;
    const TfStyle *m_style;
    State m_state = NotConnected;
    QPlainTextEdit *m_output;
    QLabel *m_prompt;
    InputLine *m_input;
};
