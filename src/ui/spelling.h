// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QSyntaxHighlighter>

class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class SpellChecker;

// A wavy underline under misspelled words, as they are typed.
class SpellHighlighter : public QSyntaxHighlighter {
public:
    SpellHighlighter(QTextDocument *doc, const SpellChecker *spell, const QColor &color);
    void setEnabled(bool on);
    bool isEnabled() const { return m_enabled; }
    void setColor(const QColor &color);

protected:
    void highlightBlock(const QString &text) override;

private:
    const SpellChecker *m_spell;
    QColor m_color;
    bool m_enabled = true;
};

// Goes through the misspelled words in an input box, one at a time:
// change it, ignore it, or add it to the dictionary.
class SpellCheckDialog : public QDialog {
    Q_OBJECT
public:
    SpellCheckDialog(QPlainTextEdit *input, SpellChecker *spell, QWidget *parent = nullptr);
    QString word() const;	// the one shown, or empty when done

private:
    void next();	// the first misspelled word at or after m_from
    void change(bool all);

    QPlainTextEdit *m_input;
    SpellChecker *m_spell;
    int m_from = 0;	// where to look from
    int m_start = -1, m_length = 0;	// the word shown
    QLabel *m_heading;
    QLineEdit *m_context;
    QLineEdit *m_changeTo;
    QListWidget *m_suggestions;
    QPushButton *m_change, *m_changeAll, *m_ignore, *m_ignoreAll, *m_add;
};
