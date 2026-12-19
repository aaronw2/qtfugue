// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "helpwindow.h"
#include "core/links.h"

#include <QAbstractTextDocumentLayout>
#include <QDesktopServices>
#include <QEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextTable>
#include <QUrl>
#include <QVBoxLayout>

#include <utility>

HelpWindow::HelpWindow(QWidget *parent) : QDialog(parent)
{
    m_text = new QTextBrowser;
    m_text->setObjectName(QStringLiteral("helpPage"));
    m_text->setOpenLinks(false);	// see follow()
    m_backButton = new QPushButton(tr("&Back"));
    m_backButton->setObjectName(QStringLiteral("helpBack"));
    m_forwardButton = new QPushButton(tr("F&orward"));
    m_find = new QLineEdit;
    m_find->setObjectName(QStringLiteral("helpFind"));
    m_find->setPlaceholderText(tr("Search this page"));
    m_find->setClearButtonEnabled(true);
    auto *findLabel = new QLabel(tr("&Find:"));
    findLabel->setBuddy(m_find);
    m_status = new QLabel;
    for (QPushButton *b : {m_backButton, m_forwardButton})
        b->setAutoDefault(false);	// Enter in the find field finds

    auto *top = new QHBoxLayout;
    top->addWidget(m_backButton);
    top->addWidget(m_forwardButton);
    top->addStretch(1);
    top->addWidget(m_status);
    top->addWidget(findLabel);
    top->addWidget(m_find);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(m_text, 1);

    connect(m_backButton, &QPushButton::clicked, this, [this] { go(&m_back, &m_forward); });
    connect(m_forwardButton, &QPushButton::clicked, this, [this] { go(&m_forward, &m_back); });
    connect(m_text, &QTextBrowser::anchorClicked, this, &HelpWindow::follow);
    connect(m_find, &QLineEdit::textChanged, m_status, &QLabel::clear);
    connect(m_find, &QLineEdit::returnPressed, this, [this] { find(false); });
    auto *older = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Return), m_find);
    older->setContext(Qt::WidgetShortcut);
    connect(older, &QShortcut::activated, this, [this] { find(true); });
    auto *open = new QShortcut(QKeySequence::Find, this);
    connect(open, &QShortcut::activated, this, [this] {
        m_find->setFocus();
        m_find->selectAll();
    });
    updateButtons();
    m_text->setFocus();
    resize(860, 700);
}

bool HelpWindow::load(const QString &page)
{
    if (page == m_at.page)
        return true;
    if (page.contains(QLatin1Char('/')))
        return false;
    QFile f(QStringLiteral(":/docs/") + page);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    // Changed before the view lays it out: changing a Markdown table once
    // it is laid out makes Qt misplace or drop what comes after it.
    auto *doc = new QTextDocument(this);
    doc->setDefaultFont(m_text->font());
    doc->setMarkdown(QString::fromUtf8(f.readAll()));
    // in a table Markdown writes | as \|, and Qt leaves the \ in code
    QTextCursor c(doc);
    while (!(c = doc->find(QStringLiteral("\\|"), c)).isNull()) {
        if (!c.currentTable())
            continue;
        c.setPosition(c.selectionStart());
        c.deleteChar();
    }
    m_text->setDocument(doc);
    delete m_doc;
    m_doc = doc;
    m_at.page = page;
    setWindowTitle(doc->firstBlock().text());
    m_status->clear();
    return true;
}

void HelpWindow::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    // a page's links are coloured when it is loaded: load it again
    if (event->type() == QEvent::PaletteChange && !m_at.page.isEmpty()) {
        const QString page = std::exchange(m_at.page, QString());
        const int scroll = m_text->verticalScrollBar()->value();
        load(page);
        m_text->verticalScrollBar()->setValue(scroll);
    }
}

// Headings are linked to as on GitHub: in small letters, without
// punctuation, and with - for a space.
static QString headingLink(const QString &text)
{
    QString link;
    for (const QChar ch : text.toLower()) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-'))
            link += ch;
        else if (ch == QLatin1Char(' '))
            link += QLatin1Char('-');
    }
    return link;
}

int HelpWindow::headingTop(const QString &heading) const
{
    const QTextDocument *doc = m_text->document();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
        if (b.blockFormat().headingLevel() > 0 && headingLink(b.text()) == heading)
            return int(doc->documentLayout()->blockBoundingRect(b).top());
    return -1;
}

bool HelpWindow::showPage(const QString &page, const QString &heading)
{
    Place was = m_at;
    was.scroll = m_text->verticalScrollBar()->value();
    if (!load(page))
        return false;
    const int top = heading.isEmpty() ? 0 : headingTop(heading);
    if (!was.page.isEmpty()) {
        m_back << was;
        m_forward.clear();
    }
    m_text->verticalScrollBar()->setValue(qMax(0, top));
    updateButtons();
    return top >= 0;
}

void HelpWindow::follow(const QUrl &url)
{
    if (Links::isWeb(url)) {
        if (!QDesktopServices::openUrl(url))
            QMessageBox::warning(this, tr("Open Link"),
                                 tr("Couldn't open %1 in a web browser.").arg(url.toDisplayString()));
        return;
    }
    showPage(url.path().isEmpty() ? m_at.page : url.path(), url.fragment());
}

void HelpWindow::go(QList<Place> *from, QList<Place> *to)
{
    if (from->isEmpty())
        return;
    Place was = m_at;
    was.scroll = m_text->verticalScrollBar()->value();
    const Place next = from->takeLast();
    if (load(next.page)) {
        *to << was;
        m_text->document()->documentLayout()->documentSize();	// laid out, so it can scroll
        m_text->verticalScrollBar()->setValue(next.scroll);
    }
    updateButtons();
}

void HelpWindow::find(bool backward)
{
    const QString what = m_find->text();
    if (what.isEmpty())
        return;
    const auto flags = backward ? QTextDocument::FindBackward : QTextDocument::FindFlags();
    const QTextCursor before = m_text->textCursor();
    if (!m_text->find(what, flags)) {
        // from the other end
        m_text->moveCursor(backward ? QTextCursor::End : QTextCursor::Start);
        if (!m_text->find(what, flags)) {
            m_text->setTextCursor(before);
            m_status->setText(tr("No matches"));
            return;
        }
    }
    m_status->clear();
}

void HelpWindow::updateButtons()
{
    m_backButton->setEnabled(!m_back.isEmpty());
    m_forwardButton->setEnabled(!m_forward.isEmpty());
}
