// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;

// Find in a tab's output: plain text or a regular expression, every match
// marked, Enter for the next (older) one, Shift+Enter for the previous.
class SearchBar : public QWidget {
    Q_OBJECT
public:
    SearchBar(QPlainTextEdit *view, QWidget *parent = nullptr);

    void open();	// show, with the selected text if there is some
    void close();
    bool findNext(bool backward);	// backward: towards older output
    int matchCount() const { return m_count; }
    QLineEdit *field() const { return m_field; }

signals:
    void closed();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void markAll();

    QPlainTextEdit *m_view;
    QLineEdit *m_field;
    QCheckBox *m_case, *m_regexp;
    QLabel *m_status;
    int m_count = 0;
};
