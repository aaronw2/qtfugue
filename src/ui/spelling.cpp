// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spelling.h"

#include "core/spellchecker.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextBlock>
#include <QVBoxLayout>

// ---- SpellHighlighter ----

SpellHighlighter::SpellHighlighter(QTextDocument *doc, const SpellChecker *spell, const QColor &color)
    : QSyntaxHighlighter(doc), m_spell(spell), m_color(color)
{
}

void SpellHighlighter::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    rehighlight();
}

void SpellHighlighter::setColor(const QColor &color)
{
    if (color == m_color)
        return;
    m_color = color;
    if (m_enabled)
        rehighlight();
}

void SpellHighlighter::highlightBlock(const QString &text)
{
    if (!m_enabled || !m_spell || !m_spell->isReady())
        return;
    QTextCharFormat f;
    f.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
    f.setUnderlineColor(m_color);
    // a block is one line of the box, so "/" commands are seen per line too
    const auto bad = m_spell->misspelled(text);
    for (const auto &w : bad)
        setFormat(w.start, w.length, f);
}

// ---- SpellCheckDialog ----

SpellCheckDialog::SpellCheckDialog(QPlainTextEdit *input, SpellChecker *spell, QWidget *parent)
    : QDialog(parent), m_input(input), m_spell(spell)
{
    setWindowTitle(tr("Check Spelling"));
    m_heading = new QLabel;
    m_context = new QLineEdit;
    m_context->setReadOnly(true);
    m_context->setAccessibleName(tr("The word in its line"));
    m_changeTo = new QLineEdit;
    m_changeTo->setObjectName(QStringLiteral("changeTo"));
    m_suggestions = new QListWidget;
    m_suggestions->setObjectName(QStringLiteral("suggestions"));
    m_suggestions->setAccessibleName(tr("Suggestions"));

    m_change = new QPushButton(tr("&Change"));
    m_changeAll = new QPushButton(tr("Change A&ll"));
    m_ignore = new QPushButton(tr("&Ignore"));
    m_ignoreAll = new QPushButton(tr("I&gnore All"));
    m_add = new QPushButton(tr("&Add to Dictionary"));
    m_add->setObjectName(QStringLiteral("add"));
    m_ignoreAll->setToolTip(tr("Ignore this word everywhere until QtFugue closes"));
    m_add->setToolTip(tr("Never mark this word again (saved in %1)")
                          .arg(QDir::toNativeSeparators(SpellChecker::personalDictionaryPath())));
    m_change->setDefault(true);

    auto *form = new QFormLayout;
    form->addRow(tr("I&n:"), m_context);
    form->addRow(tr("C&hange to:"), m_changeTo);
    form->addRow(tr("&Suggestions:"), m_suggestions);

    auto *actions = new QVBoxLayout;
    for (QPushButton *b : {m_change, m_changeAll, m_ignore, m_ignoreAll, m_add})
        actions->addWidget(b);
    actions->addStretch(1);

    auto *grid = new QHBoxLayout;
    grid->addLayout(form, 1);
    grid->addLayout(actions);

    auto *close = new QDialogButtonBox(QDialogButtonBox::Close);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_heading);
    layout->addLayout(grid, 1);
    layout->addWidget(close);

    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_suggestions, &QListWidget::currentTextChanged, m_changeTo, &QLineEdit::setText);
    connect(m_suggestions, &QListWidget::itemActivated, this, [this] { change(false); });
    connect(m_change, &QPushButton::clicked, this, [this] { change(false); });
    connect(m_changeAll, &QPushButton::clicked, this, [this] { change(true); });
    connect(m_ignore, &QPushButton::clicked, this, [this] {
        m_from = m_start + m_length;
        next();
    });
    connect(m_ignoreAll, &QPushButton::clicked, this, [this] {
        m_spell->ignore(word());
        next();
    });
    connect(m_add, &QPushButton::clicked, this, [this] {
        m_spell->addToDictionary(word());
        next();
    });
    resize(520, 340);
    next();
}

QString SpellCheckDialog::word() const
{
    return m_start < 0 ? QString() : m_input->toPlainText().mid(m_start, m_length);
}

void SpellCheckDialog::next()
{
    const QString text = m_input->toPlainText();
    const auto bad = m_spell->misspelled(text);
    m_start = -1;
    for (const auto &w : bad) {
        if (w.start >= m_from) {
            m_start = w.start;
            m_length = w.length;
            break;
        }
    }
    const bool found = m_start >= 0;
    for (QWidget *w : std::initializer_list<QWidget *>{m_change, m_changeAll, m_ignore, m_ignoreAll,
                                                       m_add, m_changeTo, m_suggestions})
        w->setEnabled(found);
    m_suggestions->clear();
    if (!found) {
        m_heading->setText(tr("No more spelling mistakes."));
        m_context->clear();
        m_changeTo->clear();
        return;
    }
    const QString w = text.mid(m_start, m_length);
    m_heading->setText(tr("Not in the dictionary: <b>%1</b>").arg(w.toHtmlEscaped()));
    // the line it's in, with the word selected
    const int lineStart = int(text.lastIndexOf(QLatin1Char('\n'), m_start > 0 ? m_start - 1 : 0)) + 1;
    int lineEnd = int(text.indexOf(QLatin1Char('\n'), m_start));
    if (lineEnd < 0)
        lineEnd = int(text.size());
    m_context->setText(text.mid(lineStart, lineEnd - lineStart));
    m_context->setSelection(m_start - lineStart, m_length);
    const QStringList s = m_spell->suggest(w);
    m_suggestions->addItems(s);
    if (!s.isEmpty())
        m_suggestions->setCurrentRow(0);
    else
        m_changeTo->setText(w);
    // show it in the box as well
    QTextCursor c = m_input->textCursor();
    c.setPosition(m_start);
    c.setPosition(m_start + m_length, QTextCursor::KeepAnchor);
    m_input->setTextCursor(c);
}

void SpellCheckDialog::change(bool all)
{
    const QString from = word(), to = m_changeTo->text();
    if (from.isEmpty())
        return;
    QTextCursor c = m_input->textCursor();
    c.beginEditBlock();
    if (all) {
        // every misspelling of the same word from here on
        const auto bad = m_spell->misspelled(m_input->toPlainText());
        for (int i = int(bad.size()) - 1; i >= 0; --i) {
            if (bad.at(i).text != from || bad.at(i).start < m_start)
                continue;
            c.setPosition(bad.at(i).start);
            c.setPosition(bad.at(i).start + bad.at(i).length, QTextCursor::KeepAnchor);
            c.insertText(to);
        }
    } else {
        c.setPosition(m_start);
        c.setPosition(m_start + m_length, QTextCursor::KeepAnchor);
        c.insertText(to);
    }
    c.endEditBlock();
    m_from = m_start + int(to.size());
    next();
}
