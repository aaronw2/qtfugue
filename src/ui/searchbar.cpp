// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "searchbar.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextDocument>
#include <QToolButton>

namespace {
constexpr int MAX_MARKED = 5000;	// matches marked in the view at most
}

SearchBar::SearchBar(QPlainTextEdit *view, QWidget *parent) : QWidget(parent), m_view(view)
{
    m_field = new QLineEdit;
    m_field->setPlaceholderText(tr("Search the output"));
    m_field->setClearButtonEnabled(true);
    m_field->setAccessibleName(tr("Search the output"));
    auto *prev = new QToolButton;
    prev->setArrowType(Qt::UpArrow);
    prev->setToolTip(tr("Previous match, older (Shift+Enter)"));
    prev->setAccessibleName(tr("Previous match"));
    auto *next = new QToolButton;
    next->setArrowType(Qt::DownArrow);
    next->setToolTip(tr("Next match, newer (Enter)"));
    next->setAccessibleName(tr("Next match"));
    m_case = new QCheckBox(tr("Match &case"));
    m_regexp = new QCheckBox(tr("Regular e&xpression"));
    m_status = new QLabel;
    auto *close = new QToolButton;
    close->setText(tr("Close"));
    close->setToolTip(tr("Close the search (Esc)"));
    close->setAutoRaise(true);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 2, 0, 2);
    layout->addWidget(m_field, 1);
    layout->addWidget(prev);
    layout->addWidget(next);
    layout->addWidget(m_case);
    layout->addWidget(m_regexp);
    layout->addWidget(m_status);
    layout->addWidget(close);
    setFocusProxy(m_field);

    connect(m_field, &QLineEdit::textChanged, this, [this] {
        markAll();
        // jump to the newest match as you type
        QTextCursor c = m_view->textCursor();
        c.movePosition(QTextCursor::End);
        m_view->setTextCursor(c);
        findNext(true);
    });
    connect(m_case, &QCheckBox::toggled, this, &SearchBar::markAll);
    connect(m_regexp, &QCheckBox::toggled, this, &SearchBar::markAll);
    connect(prev, &QToolButton::clicked, this, [this] { findNext(true); });
    connect(next, &QToolButton::clicked, this, [this] { findNext(false); });
    connect(close, &QToolButton::clicked, this, &SearchBar::close);
}

void SearchBar::open()
{
    const QString sel = m_view->textCursor().selectedText();
    if (!sel.isEmpty() && !sel.contains(QChar::ParagraphSeparator))
        m_field->setText(sel);
    setVisible(true);
    m_field->setFocus();
    m_field->selectAll();
    markAll();
}

void SearchBar::close()
{
    setVisible(false);
    m_view->setExtraSelections({});
    emit closed();
}

void SearchBar::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        close();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        findNext(event->modifiers() & Qt::ShiftModifier);
        return;
    default:
        QWidget::keyPressEvent(event);
    }
}

bool SearchBar::findNext(bool backward)
{
    const QString text = m_field->text();
    if (text.isEmpty())
        return false;
    QTextDocument::FindFlags flags;
    if (backward)
        flags |= QTextDocument::FindBackward;
    if (m_case->isChecked())
        flags |= QTextDocument::FindCaseSensitively;
    QTextDocument *doc = m_view->document();
    QTextCursor from = m_view->textCursor();
    QTextCursor found;
    auto find = [&](const QTextCursor &start) {
        if (m_regexp->isChecked()) {
            QRegularExpression re(text, m_case->isChecked()
                                            ? QRegularExpression::NoPatternOption
                                            : QRegularExpression::CaseInsensitiveOption);
            return re.isValid() ? doc->find(re, start, flags) : QTextCursor();
        }
        return doc->find(text, start, flags);
    };
    found = find(from);
    if (found.isNull()) {	// wrap round
        QTextCursor edge(doc);
        edge.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
        found = find(edge);
    }
    if (found.isNull())
        return false;
    m_view->setTextCursor(found);
    m_view->centerCursor();
    return true;
}

void SearchBar::markAll()
{
    QList<QTextEdit::ExtraSelection> marks;
    m_count = 0;
    const QString text = m_field->text();
    QString problem;
    if (!text.isEmpty()) {
        const bool cs = m_case->isChecked();
        QRegularExpression re;
        if (m_regexp->isChecked()) {
            re = QRegularExpression(text, cs ? QRegularExpression::NoPatternOption
                                             : QRegularExpression::CaseInsensitiveOption);
            if (!re.isValid())
                problem = tr("Not a valid expression");
        }
        QTextCharFormat mark;
        mark.setBackground(palette().color(QPalette::Highlight));
        mark.setForeground(palette().color(QPalette::HighlightedText));
        for (QTextBlock b = m_view->document()->begin(); problem.isEmpty() && b.isValid();
             b = b.next()) {
            const QString line = b.text();
            auto add = [&](int start, int len) {
                ++m_count;
                if (marks.size() >= MAX_MARKED || len <= 0)
                    return;
                QTextEdit::ExtraSelection sel;
                sel.cursor = QTextCursor(b);
                sel.cursor.setPosition(b.position() + start);
                sel.cursor.setPosition(b.position() + start + len, QTextCursor::KeepAnchor);
                sel.format = mark;
                marks << sel;
            };
            if (m_regexp->isChecked()) {
                auto it = re.globalMatch(line);
                while (it.hasNext()) {
                    const auto m = it.next();
                    if (m.capturedLength() == 0)
                        break;	// an empty match would mark nothing
                    add(int(m.capturedStart()), int(m.capturedLength()));
                }
            } else {
                const Qt::CaseSensitivity sens = cs ? Qt::CaseSensitive : Qt::CaseInsensitive;
                for (int i = int(line.indexOf(text, 0, sens)); i >= 0;
                     i = int(line.indexOf(text, i + text.size(), sens)))
                    add(i, int(text.size()));
            }
        }
    }
    m_view->setExtraSelections(marks);
    if (!problem.isEmpty())
        m_status->setText(problem);
    else if (text.isEmpty())
        m_status->clear();
    else if (m_count == 0)
        m_status->setText(tr("No matches"));
    else
        m_status->setText(m_count == 1 ? tr("1 match") : tr("%1 matches").arg(m_count));
}
