// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tfrceditor.h"
#include "core/tfrc.h"
#include "tfstyle.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSplitter>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

TfrcEditor::TfrcEditor(TfrcFile *tfrc, const TfStyle *style, const QString &helpFile, QWidget *parent)
    : QDialog(parent), m_tfrc(tfrc)
{
    setWindowTitle(tr("Edit tfrc"));
    const QString read = tfrc->exists() ? QDir::toNativeSeparators(tfrc->path()) : QString();
    const QString save = QDir::toNativeSeparators(tfrc->savePath());
    QString where;
    if (read.isEmpty())
        where = tr("There is no tfrc yet. Saving makes %1.").arg(save);
    else if (read != save)
        where = tr("Editing %1. Saving puts the changed file at %2, which QtFugue reads from then "
                   "on; %1 stays as it is, for terminal tf.").arg(read, save);
    else
        where = tr("Editing %1.").arg(read);
    auto *intro = new QLabel(where + QLatin1Char(' ')
                             + tr("tf runs these commands when QtFugue starts, so changes take "
                                  "effect the next time it starts. The help follows the word at "
                                  "the cursor; F1 shows it at once."));
    intro->setWordWrap(true);
    intro->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_edit = new QPlainTextEdit;
    m_edit->setObjectName(QStringLiteral("tfrcText"));
    m_edit->setFont(style->font());
    m_edit->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_edit->setPlainText(tfrc->text());
    m_edit->document()->setModified(false);

    m_lookup = new QLineEdit;
    m_lookup->setObjectName(QStringLiteral("helpTopic"));
    m_lookup->setPlaceholderText(tr("a command, variable or topic"));
    m_lookup->setClearButtonEnabled(true);
    m_helpTitle = new QLabel;
    m_helpTitle->setTextFormat(Qt::PlainText);
    QFont bold = m_helpTitle->font();
    bold.setBold(true);
    m_helpTitle->setFont(bold);
    m_helpText = new QTextBrowser;
    m_helpText->setObjectName(QStringLiteral("helpText"));
    m_helpText->setOpenLinks(false);
    auto *helpForm = new QFormLayout;
    helpForm->addRow(tr("&Help on:"), m_lookup);
    auto *helpPane = new QWidget;
    auto *helpLayout = new QVBoxLayout(helpPane);
    helpLayout->setContentsMargins(0, 0, 0, 0);
    helpLayout->addLayout(helpForm);
    helpLayout->addWidget(m_helpTitle);
    helpLayout->addWidget(m_helpText);

    auto *split = new QSplitter;
    split->addWidget(m_edit);
    split->addWidget(helpPane);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &TfrcEditor::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &TfrcEditor::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addWidget(split, 1);
    layout->addWidget(buttons);

    // the help follows the cursor, once it rests
    m_follow = new QTimer(this);
    m_follow->setSingleShot(true);
    m_follow->setInterval(300);
    connect(m_follow, &QTimer::timeout, this, [this] {
        const QString w = wordAtCursor();
        if (m_help.has(w))
            showTopic(w);
    });
    connect(m_edit, &QPlainTextEdit::cursorPositionChanged, m_follow, qOverload<>(&QTimer::start));
    connect(m_lookup, &QLineEdit::returnPressed, this, [this] { showTopic(m_lookup->text().trimmed()); });
    connect(m_helpText, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        if (url.scheme() == QLatin1String("topic"))
            showTopic(QUrl::fromPercentEncoding(url.path().toLatin1()));
    });
    auto *f1 = new QShortcut(QKeySequence::HelpContents, this);
    connect(f1, &QShortcut::activated, this, [this] { showTopic(QString()); });

    if (!m_help.load(helpFile)) {
        m_helpTitle->setText(tr("tf's help wasn't found"));
        m_helpText->setPlainText(QDir::toNativeSeparators(helpFile));
    } else {
        showTopic(QStringLiteral("tfrc"));
    }
    resize(1000, 640);
}

QString TfrcEditor::wordAtCursor() const
{
    const QTextCursor c = m_edit->textCursor();
    const QString line = c.block().text();
    const int at = c.positionInBlock();
    auto inWord = [&](int i) {
        const QChar ch = line.at(i);
        return ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('/')
            || ch == QLatin1Char('%') || ch == QLatin1Char('-') || ch == QLatin1Char('.');
    };
    int start = at, end = at;
    while (start > 0 && inWord(start - 1))
        --start;
    while (end < line.size() && inWord(end))
        ++end;
    QString w = line.mid(start, end - start);
    while (w.endsWith(QLatin1Char('.')) || w.endsWith(QLatin1Char('-')))
        w.chop(1);
    return w;
}

void TfrcEditor::showTopic(const QString &name)
{
    const QString want = name.isEmpty() ? wordAtCursor() : name;
    QString title;
    QString html = m_help.html(want, &title);
    if (html.isEmpty())
        html = m_help.html(want.toLower(), &title);
    if (html.isEmpty()) {
        if (!name.isEmpty() || !want.isEmpty())
            m_helpTitle->setText(tr("No help on \"%1\"").arg(want));
        return;
    }
    m_topic = want;
    m_helpTitle->setText(title);
    m_helpText->setHtml(html);
}

void TfrcEditor::accept()
{
    if (m_edit->document()->isModified()) {
        QString error;
        if (!m_tfrc->saveText(m_edit->toPlainText(), &error)) {
            QMessageBox::warning(this, windowTitle(), error);
            return;
        }
    }
    QDialog::accept();
}

void TfrcEditor::reject()
{
    if (m_edit->document()->isModified()
        && QMessageBox::question(this, windowTitle(), tr("Discard your changes to the tfrc?"),
                                 QMessageBox::Discard | QMessageBox::Cancel)
               != QMessageBox::Discard)
        return;
    QDialog::reject();
}
