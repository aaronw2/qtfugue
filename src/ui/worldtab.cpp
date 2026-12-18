// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldtab.h"

#include "tfstyle.h"

#include <QFontMetrics>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QVBoxLayout>

// ---- InputLine ----

InputLine::InputLine(QWidget *parent) : QLineEdit(parent)
{
    connect(this, &QLineEdit::returnPressed, this, [this] {
        const QString line = text();
        if (!line.isEmpty() && (m_history.isEmpty() || m_history.last() != line))
            m_history.append(line);
        if (m_history.size() > 500)
            m_history.removeFirst();
        m_pos = int(m_history.size());
        m_draft.clear();
        clear();
        emit submitted(line);	// empty lines too: tf sends them to the world
    });
}

void InputLine::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Up:
        if (m_pos > 0) {
            if (m_pos == m_history.size())
                m_draft = text();
            setText(m_history.at(--m_pos));
        }
        return;
    case Qt::Key_Down:
        if (m_pos < m_history.size()) {
            ++m_pos;
            setText(m_pos == m_history.size() ? m_draft : m_history.at(m_pos));
        }
        return;
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        emit pageKey(event->key());
        return;
    default:
        QLineEdit::keyPressEvent(event);
    }
}

// ---- WorldTab ----

WorldTab::WorldTab(const QString &world, const TfStyle *style, QWidget *parent)
    : QWidget(parent), m_world(world), m_style(style)
{
    m_output = new QPlainTextEdit(this);
    m_output->setReadOnly(true);
    m_output->setUndoRedoEnabled(false);
    m_output->setMaximumBlockCount(20000);
    m_output->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_output->setFocusPolicy(Qt::ClickFocus);
    m_output->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard
                                      | Qt::LinksAccessibleByMouse);

    m_prompt = new QLabel(this);
    m_prompt->setTextFormat(Qt::RichText);
    m_prompt->setVisible(false);

    m_input = new InputLine(this);
    m_input->setAccessibleName(world.isEmpty() ? tr("Command for tf")
                                               : tr("Command for %1").arg(world));
    connect(m_input, &InputLine::submitted, this,
            [this](const QString &line) { emit lineEntered(m_world, line); });
    connect(m_input, &InputLine::pageKey, this, &WorldTab::scrollPage);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addWidget(m_output, 1);
    layout->addWidget(m_prompt);
    layout->addWidget(m_input);
    setFocusProxy(m_input);
    applyStyle();
}

void WorldTab::applyStyle()
{
    QPalette pal = m_output->palette();
    pal.setColor(QPalette::Base, m_style->background());
    pal.setColor(QPalette::Text, m_style->foreground());
    m_output->setPalette(pal);
    m_output->setFont(m_style->font());
    m_input->setFont(m_style->font());
    m_prompt->setFont(m_style->font());
}

void WorldTab::appendLine(const StyledLine &line)
{
    QScrollBar *bar = m_output->verticalScrollBar();
    const bool atBottom = bar->value() >= bar->maximum() - 2;

    QTextCursor cursor(m_output->document());
    cursor.movePosition(QTextCursor::End);
    if (!m_output->document()->isEmpty())
        cursor.insertBlock();
    const auto runs = m_style->runs(line);
    for (const auto &run : runs) {
        // tf sends a tab as itself; the view shows it as spaces to a tab stop
        cursor.insertText(run.text, m_style->format(run.attr));
    }
    if (atBottom)
        bar->setValue(bar->maximum());
}

void WorldTab::setPrompt(const StyledLine &prompt)
{
    if (prompt.text.isEmpty()) {
        m_prompt->clear();
        m_prompt->setVisible(false);
        return;
    }
    QString html;
    const auto runs = m_style->runs(prompt);
    for (const auto &run : runs) {
        const QTextCharFormat f = m_style->format(run.attr);
        QString style = QStringLiteral("color:%1;").arg(f.foreground().color().name());
        if (f.background().style() != Qt::NoBrush)
            style += QStringLiteral("background-color:%1;").arg(f.background().color().name());
        if (f.fontWeight() == QFont::Bold)
            style += QStringLiteral("font-weight:bold;");
        if (f.fontUnderline())
            style += QStringLiteral("text-decoration:underline;");
        html += QStringLiteral("<span style=\"%1\">%2</span>")
                    .arg(style, run.text.toHtmlEscaped().replace(QLatin1Char(' '),
                                                                QStringLiteral("&nbsp;")));
    }
    m_prompt->setText(html);
    m_prompt->setVisible(true);
}

void WorldTab::clearOutput()
{
    m_output->clear();
}

void WorldTab::focusInput()
{
    m_input->setFocus();
}

void WorldTab::scrollPage(int key)
{
    QScrollBar *bar = m_output->verticalScrollBar();
    bar->triggerAction(key == Qt::Key_PageUp ? QAbstractSlider::SliderPageStepSub
                                             : QAbstractSlider::SliderPageStepAdd);
}

QSize WorldTab::cells() const
{
    const QFontMetrics fm(m_style->font());
    const int w = m_output->viewport()->width() - 2 * int(m_output->document()->documentMargin());
    const int h = m_output->viewport()->height();
    const int cw = fm.horizontalAdvance(QLatin1Char('M'));
    return QSize(cw > 0 ? qMax(20, w / cw) : 80, fm.lineSpacing() > 0 ? qMax(5, h / fm.lineSpacing()) : 24);
}
