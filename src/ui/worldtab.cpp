// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldtab.h"

#include "attrbits.h"

#include "core/links.h"
#include "core/inputhistory.h"
#include "core/scrollback.h"
#include "core/spellchecker.h"
#include "hotkeyedit.h"
#include "searchbar.h"
#include "spelling.h"
#include "tfstyle.h"

#include <QApplication>
#include <QClipboard>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QShortcut>
#include <QSplitter>
#include <QKeyEvent>
#include <QLocale>
#include <QLabel>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QVBoxLayout>

#include <algorithm>

// ---- InputBox ----

InputBox::InputBox(QWidget *parent) : QPlainTextEdit(parent)
{
    setTabChangesFocus(true);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    // typing ends a search and leaves the history where it was
    connect(this, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_recalling)
            m_searching = false;
    });
}

void InputBox::setVisibleLines(int lines)
{
    m_lines = qMax(1, lines);
    updateGeometry();
}

QSize InputBox::sizeHint() const
{
    const QFontMetrics fm(font());
    const int margins = 2 * (frameWidth() + int(document()->documentMargin()));
    return QSize(QPlainTextEdit::sizeHint().width(), m_lines * fm.lineSpacing() + margins);
}

void InputBox::recall(const QString &text)
{
    m_recalling = true;
    setPlainText(text);
    moveCursor(QTextCursor::End);
    m_recalling = false;
}

// On a Mac, Option with a letter types a character (Option+F is \u0192), and
// Option or Command with an arrow moves by word or line, which Qt does.
#ifdef Q_OS_MACOS
static constexpr bool Mac = true;
static constexpr auto Control = Qt::MetaModifier;	// Qt's ControlModifier is Command
static constexpr auto SearchSent = Qt::MetaModifier | Qt::AltModifier;
#else
static constexpr bool Mac = false;
static constexpr auto Control = Qt::ControlModifier;
static constexpr auto SearchSent = Qt::KeyboardModifiers(Qt::AltModifier);
#endif

bool InputBox::editKey(const QKeyEvent *event, bool act)
{
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    if (mods != Control && mods != Qt::AltModifier)
        return false;
    const bool control = mods == Control;
    if (Mac && !control && event->key() != Qt::Key_Backspace)
        return false;
    QTextCursor c = textCursor();
    const QString text = toPlainText();
    const int at = c.position();
    int to = at;
    bool erase = false;
    auto letter = [&text](int i) { return text.at(i).isLetterOrNumber() || text.at(i) == QLatin1Char('_'); };
    auto wordBack = [&] {
        while (to > 0 && !letter(to - 1))
            --to;
        while (to > 0 && letter(to - 1))
            --to;
    };
    auto wordForward = [&] {
        while (to < text.size() && !letter(to))
            ++to;
        while (to < text.size() && letter(to))
            ++to;
    };
    switch (event->key()) {
    case Qt::Key_A:
        if (!control)
            return false;
        to = 0;
        break;
    case Qt::Key_E:
        if (!control)
            return false;
        to = int(text.size());
        break;
    case Qt::Key_U:
        if (!control)
            return false;
        to = 0;
        erase = true;
        break;
    case Qt::Key_K:
        if (!control)
            return false;
        to = int(text.size());
        erase = true;
        break;
    case Qt::Key_W:	// to a space, as tf's and bash's
        if (!control)
            return false;
        while (to > 0 && text.at(to - 1).isSpace())
            --to;
        while (to > 0 && !text.at(to - 1).isSpace())
            --to;
        erase = true;
        break;
    case Qt::Key_B:
        if (!control)
            wordBack();
        else if (c.movePosition(QTextCursor::PreviousCharacter))
            to = c.position();
        break;
    case Qt::Key_F:	// Ctrl+F is Find; on a Mac that is Command+F
        if (control && !Mac)
            return false;
        if (!control)
            wordForward();
        else if (c.movePosition(QTextCursor::NextCharacter))
            to = c.position();
        break;
    case Qt::Key_D:
        if (!control)
            wordForward();
        else if (c.movePosition(QTextCursor::NextCharacter))
            to = c.position();
        erase = true;
        break;
    case Qt::Key_Backspace:
        if (control)
            return false;
        wordBack();
        erase = true;
        break;
    case Qt::Key_T: {	// swap the characters around the cursor
        if (!control)
            return false;
        if (!act)
            return true;
        const int second = at == text.size() ? at - 1 : at;
        if (second < 1)
            return true;
        const QString pair = text.mid(second - 1, 2);
        if (pair.contains(QLatin1Char('\n')) || pair.at(0).isSurrogate() || pair.at(1).isSurrogate())
            return true;
        c.setPosition(second - 1);
        c.setPosition(second + 1, QTextCursor::KeepAnchor);
        c.insertText(QString(pair.at(1)) + pair.at(0));
        setTextCursor(c);
        return true;
    }
    default:
        return false;
    }
    if (!act)
        return true;
    c.setPosition(at);
    c.setPosition(to, erase ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
    if (erase)
        c.removeSelectedText();	// Ctrl+Z brings it back
    setTextCursor(c);
    ensureCursorVisible();
    return true;
}

bool InputBox::event(QEvent *event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        auto *key = static_cast<QKeyEvent *>(event);
        // these keys are the box's, even if a menu or button has the same one
        if (editKey(key, false)) {
            event->accept();
            return true;
        }
        // a number pad key types, unless a button or macro has it
        if (HotKeyEdit::isKeypadCharacter(key->keyCombination())) {
            const auto actions = window()->actions();
            for (const QAction *a : actions) {
                if (a->shortcut() == QKeySequence(key->keyCombination())) {
                    event->ignore();	// leaves it to them
                    return true;
                }
            }
        }
    }
    return QPlainTextEdit::event(event);
}

void InputBox::keyPressEvent(QKeyEvent *event)
{
    if (editKey(event, true))
        return;
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    const bool plain = mods == Qt::NoModifier;
    QString text;
    auto back = [&] { return m_history && m_history->back(toPlainText(), &text); };
    auto forward = [&] { return m_history && m_history->forward(&text); };
    auto search = [&](bool backward) {
        if (!m_history)
            return false;
        if (!m_searching) {	// the prefix is what was typed before the cursor
            m_searchPrefix = toPlainText().left(textCursor().position());
            m_searching = true;
        }
        return backward ? m_history->searchBack(m_searchPrefix, toPlainText(), &text)
                        : m_history->searchForward(m_searchPrefix, &text);
    };

    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (mods & Qt::ShiftModifier)
            break;	// a new line in the box
        {
            const QString line = toPlainText();
            if (m_history)
                m_history->add(line);
            m_searching = false;
            emit submitted(line);
        }
        return;
    case Qt::Key_Up:
    case Qt::Key_Down:
        if (plain) {
            const bool up = event->key() == Qt::Key_Up;
            QTextCursor c = textCursor();
            // inside several lines the arrows move; at the edge they recall
            if (!c.movePosition(up ? QTextCursor::Up : QTextCursor::Down)) {
                if (up ? back() : forward())
                    recall(text);
                return;
            }
        }
        break;
    case Qt::Key_P:
    case Qt::Key_N: {
        const bool p = event->key() == Qt::Key_P;
        if (mods == Control) {	// tf's ^P and ^N
            if (p ? back() : forward())
                recall(text);
            return;
        }
        if (mods == SearchSent) {	// tf's Esc-p and Esc-n
            if (search(p))
                recall(text);
            m_searching = true;	// recall() kept it; keep it after no match too
            return;
        }
        break;
    }
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        if (plain) {
            emit pageKey(event->key());
            return;
        }
        break;
    default:
        break;
    }
    QPlainTextEdit::keyPressEvent(event);
}

// ---- WorldTab ----

WorldTab::WorldTab(const QString &world, const TfStyle *style, const InputFormats *formats,
                   QWidget *parent)
    : QWidget(parent), m_world(world), m_style(style), m_formats(formats)
{
    m_output = new QPlainTextEdit;
    m_output->setReadOnly(true);
    m_output->setUndoRedoEnabled(false);
    m_output->setMaximumBlockCount(MaxLines);
    m_output->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_output->setFocusPolicy(Qt::ClickFocus);
    m_output->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard
                                      | Qt::LinksAccessibleByMouse);

    m_output->installEventFilter(this);	// typing there goes to the input box
    // links: a click opens them, the pointer and a tip show them
    m_output->viewport()->installEventFilter(this);
    m_output->viewport()->setMouseTracking(true);
    m_output->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_output, &QWidget::customContextMenuRequested, this, &WorldTab::showContextMenu);

    m_prompt = new QLabel;
    m_prompt->setTextFormat(Qt::RichText);
    m_prompt->setAutoFillBackground(true);	// its colours are the output's
    m_prompt->setVisible(false);

    // how the line is sent, and to whom
    m_modeRow = new QWidget;
    m_modeRow->setObjectName(QStringLiteral("sendAs"));
    m_modeRow->setAccessibleName(tr("Send as"));
    auto *modes = new QHBoxLayout(m_modeRow);
    modes->setContentsMargins(0, 0, 0, 0);
    m_mode = new QButtonGroup(this);
    for (int m = 0; m < InputFormats::ModeCount; ++m) {
        auto *b = new QRadioButton(InputFormats::modeName(InputFormats::Mode(m)));
        b->setToolTip(tr("Send typed lines this way (%1). "
                         "A line starting with / is always a tf command.")
                          .arg(QKeySequence(QStringLiteral("Ctrl+%1").arg(m + 1))
                                   .toString(QKeySequence::NativeText)));
        b->setFocusPolicy(Qt::NoFocus);	// typing stays in the input box
        m_mode->addButton(b, m);
        modes->addWidget(b);
    }
    m_mode->button(InputFormats::Command)->setChecked(true);

    m_targetLabel = new QLabel(tr("&To:"));
    m_target = new QComboBox;
    m_target->setEditable(true);
    m_target->setInsertPolicy(QComboBox::NoInsert);
    m_target->setMinimumContentsLength(14);
    m_target->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_target->lineEdit()->setPlaceholderText(tr("Name or names"));
    m_target->setToolTip(tr("Who to whisper or page: a name, or several with spaces between them"));
    m_targetLabel->setBuddy(m_target);
    m_mail = new QCheckBox(tr("Mail"));
    m_mail->setObjectName(QStringLiteral("pageMail"));
    m_mail->setToolTip(tr("Leave your pages as mail, for people who aren't connected (page #mail)"));
    m_mail->setFocusPolicy(Qt::NoFocus);	// typing stays in the input box

    m_length = new QLabel;
    m_length->setToolTip(tr("Length of the longest line the world receives, in bytes, "
                            "and the server's limit"));

    m_input = new InputBox;
    m_inputHistory = std::make_unique<InputHistory>(world, true);
    m_input->setHistory(m_inputHistory.get());
    m_input->setAccessibleName(world.isEmpty() ? tr("Command for tf")
                                               : tr("Command for %1").arg(world));
    m_input->setToolTip(tr("Enter sends. Shift+Enter starts a new line; each line is sent "
                           "on its own. Up and Down (or %1+P and %1+N) go through the lines "
                           "sent; %2+P and %2+N find ones starting with what you typed. "
                           "%1+A, %1+E and %1+U go to the start, go to the end, and erase "
                           "back to the start.")
                            .arg(Mac ? tr("Control") : tr("Ctrl"), Mac ? tr("Control+Option") : tr("Alt")));
    m_input->setToolTipDuration(4000);
    m_input->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_input, &QWidget::customContextMenuRequested, this, &WorldTab::showInputMenu);

    auto *options = new QHBoxLayout;
    options->setContentsMargins(0, 0, 0, 0);
    options->addWidget(m_modeRow);
    options->addWidget(m_targetLabel);
    options->addWidget(m_target);
    options->addWidget(m_mail);
    options->addStretch(1);
    options->addWidget(m_length);

    auto *bottom = new QWidget;
    auto *bottomLayout = new QVBoxLayout(bottom);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->addWidget(m_prompt);
    bottomLayout->addLayout(options);
    bottomLayout->addWidget(m_input, 1);

    // the input area can be dragged taller or shorter
    m_search = new SearchBar(m_output);
    m_search->setVisible(false);
    connect(m_search, &SearchBar::closed, this, &WorldTab::focusInput);
    auto *top = new QWidget;
    auto *topLayout = new QVBoxLayout(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(0);
    topLayout->addWidget(m_output, 1);
    topLayout->addWidget(m_search);

    m_splitter = new QSplitter(Qt::Vertical);
    m_splitter->addWidget(top);
    m_splitter->addWidget(bottom);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 0);
    m_splitter->setCollapsible(0, false);
    m_splitter->setCollapsible(1, false);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_splitter);

    for (int m = 0; m < InputFormats::ModeCount; ++m) {
        auto *sc = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(m + 1)), this);
        sc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(sc, &QShortcut::activated, this, [this, m] { chooseMode(InputFormats::Mode(m)); });
    }

    connect(m_input, &InputBox::submitted, this, &WorldTab::submit);
    connect(m_input, &InputBox::pageKey, this, &WorldTab::scrollPage);
    connect(m_input, &QPlainTextEdit::textChanged, this, &WorldTab::updateLength);
    connect(m_mode, &QButtonGroup::idClicked, this,
            [this](int m) { chooseMode(InputFormats::Mode(m)); });
    connect(m_mode, &QButtonGroup::idToggled, this, [this](int, bool on) {
        if (!on)
            return;	// the button it replaces
        updateTarget();
        updateLength();
    });
    connect(m_mail, &QCheckBox::toggled, this, &WorldTab::updateLength);
    connect(m_target, &QComboBox::editTextChanged, this, &WorldTab::updateLength);
    connect(m_target->lineEdit(), &QLineEdit::returnPressed, this, &WorldTab::focusInput);

    // tf's own tab takes tf commands only
    if (world.isEmpty()) {
        m_modeRow->setVisible(false);
        m_modeRow->setEnabled(false);
    }

    setFocusProxy(m_input);
    applyStyle();
    updateTarget();
    updateLength();
}

InputFormats::Mode WorldTab::mode() const
{
    return InputFormats::Mode(m_mode->checkedId());
}

void WorldTab::setMode(InputFormats::Mode mode)
{
    m_mode->button(mode)->setChecked(true);
}

void WorldTab::chooseMode(InputFormats::Mode mode)
{
    setMode(mode);
    if (InputFormats::needsTarget(mode) && target().isEmpty())
        m_target->setFocus();
    else
        focusInput();
}

QString WorldTab::target() const
{
    return m_target->currentText().trimmed();
}

void WorldTab::setTarget(const QString &target)
{
    m_target->setEditText(target);
}

void WorldTab::sendTo(InputFormats::Mode mode, const QString &target)
{
    setTarget(target);
    m_mail->setChecked(false);	// "Page" in the menu is a page
    chooseMode(mode);
}

void WorldTab::updateTarget()
{
    const bool needs = InputFormats::needsTarget(mode());
    m_targetLabel->setVisible(needs);
    m_target->setVisible(needs);
    m_mail->setVisible(mode() == InputFormats::Page);
}

InputFormats::Mode WorldTab::sendMode() const
{
    return mode() == InputFormats::Page && m_mail->isChecked() ? InputFormats::PageMail : mode();
}

void WorldTab::formatsChanged()
{
    updateLength();
}

void WorldTab::updateLength()
{
    const int limit = m_formats->limit;
    const int n = m_formats->longestLine(sendMode(), target(), m_input->toPlainText());
    const bool over = n >= limit;
    m_length->setText(tr("%1 / %2").arg(n).arg(limit));
    if (over == m_overLimit)
        return;
    m_overLimit = over;
    showOverLimit();
}

void WorldTab::showOverLimit()
{
    QPalette in, len;	// the application's, but for what is set here
    if (m_overLimit) {
        in.setColor(QPalette::Text, m_style->warning());
        len.setColor(QPalette::WindowText, m_style->warning());
    }
    m_input->setPalette(in);
    m_length->setPalette(len);
    m_length->setAccessibleDescription(m_overLimit ? tr("Over the server's limit") : QString());
}

void WorldTab::submit(const QString &text)
{
    const InputFormats::Mode m = sendMode();
    const QStringList lines = text.split(QLatin1Char('\n'));
    // a whisper or page needs someone to go to
    if (InputFormats::needsTarget(m) && target().isEmpty()) {
        for (const QString &line : lines) {
            if (!line.isEmpty() && !line.startsWith(QLatin1Char('/'))) {
                m_length->setText(tr("Enter a name first"));
                m_target->setFocus();
                return;
            }
        }
    }
    m_input->clear();
    for (const QString &line : lines)
        emit lineEntered(m_world, line.isEmpty() ? line : m_formats->compose(m, target(), line));
    if (InputFormats::needsTarget(m)) {
        // most recent names first
        const QString t = target();
        const int i = m_target->findText(t, Qt::MatchFixedString);
        if (i >= 0)
            m_target->removeItem(i);
        m_target->insertItem(0, t);
        while (m_target->count() > 20)
            m_target->removeItem(m_target->count() - 1);
        m_target->setCurrentIndex(0);
    }
    updateLength();
}

void WorldTab::applyStyle()
{
    QPalette pal = m_output->palette();
    pal.setColor(QPalette::Base, m_style->background());
    pal.setColor(QPalette::Text, m_style->foreground());
    m_output->setPalette(pal);
    m_output->setFont(m_style->font());
    m_input->setFont(m_style->font());
    m_input->updateGeometry();
    if (m_spellHighlighter)
        m_spellHighlighter->setColor(m_style->misspelled());
    m_prompt->setFont(m_style->font());
    QPalette prompt = m_prompt->palette();
    prompt.setColor(QPalette::Window, m_style->background());
    m_prompt->setPalette(prompt);
}

void WorldTab::applyTheme()
{
    applyStyle();
    showOverLimit();
    if (!m_promptLine.text.isEmpty())
        setPrompt(m_promptLine);

    struct Piece {
        int start, length;
        QTextCharFormat format;
    };
    QVector<Piece> pieces;
    QTextCursor c(m_output->document());
    c.beginEditBlock();
    for (QTextBlock b = m_output->document()->begin(); b.isValid(); b = b.next()) {
        pieces.clear();	// first: changing a format can join fragments
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            const QTextCharFormat old = fragment.charFormat();
            QTextCharFormat f = m_style->restyled(old);
            if (old.isAnchor())
                f.merge(linkFormat(old.anchorHref()));
            pieces.append({fragment.position(), fragment.length(), f});
        }
        for (const Piece &p : std::as_const(pieces)) {
            c.setPosition(p.start);
            c.setPosition(p.start + p.length, QTextCursor::KeepAnchor);
            c.setCharFormat(p.format);
        }
    }
    c.endEditBlock();
}

WorldTab::~WorldTab() = default;

int WorldTab::loadHistory(int maxLines)
{
    if (m_world.isEmpty())
        return 0;
    if (!m_scrollback)
        m_scrollback = std::make_unique<Scrollback>(m_world);
    const Scrollback::Loaded saved = m_scrollback->load(maxLines);
    if (saved.lines.isEmpty())
        return 0;
    for (const StyledLine &l : saved.lines)
        appendLine(l, false);
    // a line between the saved output and this run's (not saved itself)
    appendNote(tr("---- Saved output ends, %1 ----")
                   .arg(QLocale().toString(saved.last, QLocale::ShortFormat)));
    return int(saved.lines.size());
}

void WorldTab::appendNote(const QString &text)
{
    StyledLine note;
    note.text = text.toUtf8();
    note.lineAttr = fgcolor2attr(8);	// gray
    appendLine(note, false);
}

void WorldTab::clearHistory()
{
    clearOutput();
    if (m_scrollback)
        m_scrollback->clear();
}

void WorldTab::openSearch()
{
    m_search->open();
}

void WorldTab::appendLine(const StyledLine &line, bool save)
{
    if (save && !m_world.isEmpty()) {
        if (!m_scrollback)
            m_scrollback = std::make_unique<Scrollback>(m_world);
        m_scrollback->append(line);
    }
    QScrollBar *bar = m_output->verticalScrollBar();
    const bool atBottom = bar->value() >= bar->maximum() - 2;

    QTextCursor cursor(m_output->document());
    cursor.movePosition(QTextCursor::End);
    if (!m_output->document()->isEmpty())
        cursor.insertBlock();
    const auto runs = m_style->runs(line);
    for (const auto &run : runs) {
        // tf sends a tab as itself; the view shows it as spaces to a tab stop
        cursor.insertText(run.text, m_style->format(run.attr, line.colors));
    }
    markLinks();
    if (atBottom)
        bar->setValue(bar->maximum());
}

void WorldTab::setPrompt(const StyledLine &prompt)
{
    m_promptLine = prompt;
    if (prompt.text.isEmpty()) {
        m_prompt->clear();
        m_prompt->setVisible(false);
        return;
    }
    m_prompt->setText(m_style->html(prompt));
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

// ---- links ----

QTextCharFormat WorldTab::linkFormat(const QString &address) const
{
    QTextCharFormat f;
    f.setAnchor(true);
    f.setAnchorHref(address);
    f.setForeground(m_style->link());
    f.setFontUnderline(true);
    return f;
}

void WorldTab::markLinks()
{
    const QTextBlock block = m_output->document()->lastBlock();
    const auto links = Links::find(block.text());
    for (const Links::Link &l : links) {
        QTextCursor c(block);
        c.setPosition(block.position() + l.start);
        c.setPosition(block.position() + l.start + l.length, QTextCursor::KeepAnchor);
        c.mergeCharFormat(linkFormat(l.url.toString(QUrl::FullyEncoded)));
    }
}

QUrl WorldTab::linkAt(const QPoint &pos) const
{
    // the cursor lands between characters: try the ones on both sides, and
    // take the one the point is really over
    const QTextCursor near = m_output->cursorForPosition(pos);
    const QTextBlock block = near.block();
    for (int q : {near.position(), near.position() - 1}) {
        if (q < block.position() || q >= block.position() + block.length() - 1)
            continue;
        QTextCursor a(m_output->document());
        a.setPosition(q);
        QTextCursor b(m_output->document());
        b.setPosition(q + 1);
        const QRect ra = m_output->cursorRect(a), rb = m_output->cursorRect(b);
        if (ra.top() != rb.top())	// wraps here: the char ends its line
            continue;
        if (pos.x() < ra.left() || pos.x() > rb.left() || pos.y() < ra.top() || pos.y() > ra.bottom())
            continue;
        const QTextCharFormat f = b.charFormat();	// the character before b: q
        if (f.isAnchor()) {
            const QUrl url(f.anchorHref(), QUrl::StrictMode);
            return Links::isWeb(url) ? url : QUrl();
        }
    }
    return QUrl();
}

void WorldTab::openLink(const QUrl &url)
{
    if (!Links::isWeb(url))
        return;
    if (!QDesktopServices::openUrl(url))
        QMessageBox::warning(this, tr("Open Link"),
                             tr("Couldn't open %1 in a web browser.")
                                 .arg(QString::fromLatin1(url.toEncoded())));
}

// The output has the focus after a click in it, for selecting and copying.
// What is typed then belongs in the input box; keys that copy, select or move
// through the output stay there.
bool WorldTab::typedInOutput(QKeyEvent *event)
{
    const int key = event->key();
    const Qt::KeyboardModifiers mods =
        event->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier | Qt::GroupSwitchModifier);
    // Enter mustn't send a line unseen, and a dead key's accent can't be
    // passed on: these only move the focus
    if (mods == Qt::NoModifier
        && (key == Qt::Key_Return || key == Qt::Key_Enter
            || (key >= Qt::Key_Dead_Grave && key <= Qt::Key_Dead_Longsolidusoverlay))) {
        focusInput();
        return true;
    }
#ifdef Q_OS_MACOS
    const bool types = mods == Qt::NoModifier || mods == Qt::AltModifier;	// Option
#else
    const bool types = mods == Qt::NoModifier || mods == (Qt::ControlModifier | Qt::AltModifier);	// AltGr
#endif
    const QString text = event->text();
    const bool printable = !text.isEmpty() && (text.at(0).isPrint() || text.at(0).isSurrogate());
    if (!(types && printable) && !(mods == Qt::NoModifier && key == Qt::Key_Backspace)
        && !event->matches(QKeySequence::Paste))
        return false;
    focusInput();
    QApplication::sendEvent(m_input, event);
    return true;
}

bool WorldTab::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_output && event->type() == QEvent::KeyPress
        && typedInOutput(static_cast<QKeyEvent *>(event)))
        return true;
    if (watched != m_output->viewport())
        return QWidget::eventFilter(watched, event);
    switch (event->type()) {
    case QEvent::MouseMove: {
        const auto *e = static_cast<QMouseEvent *>(event);
        const QUrl url = e->buttons() == Qt::NoButton ? linkAt(e->position().toPoint()) : QUrl();
        m_output->viewport()->setCursor(url.isEmpty() ? Qt::IBeamCursor : Qt::PointingHandCursor);
        // a tip that looks like HTML would be shown as that, and could load
        // images; the encoded address never has a '<'
        m_output->viewport()->setToolTip(QString::fromLatin1(url.toEncoded()));
        break;
    }
    case QEvent::MouseButtonPress: {
        const auto *e = static_cast<QMouseEvent *>(event);
        if (e->button() == Qt::LeftButton) {
            m_pressPos = e->position().toPoint();
            m_pressLink = linkAt(m_pressPos);
        }
        break;
    }
    case QEvent::MouseButtonRelease: {
        const auto *e = static_cast<QMouseEvent *>(event);
        // a click, not the end of a drag to select text
        if (e->button() == Qt::LeftButton && !m_pressLink.isEmpty()
            && (e->position().toPoint() - m_pressPos).manhattanLength()
                   < QApplication::startDragDistance()
            && linkAt(e->position().toPoint()) == m_pressLink) {
            const QUrl url = m_pressLink;
            m_pressLink.clear();
            openLink(url);
        }
        break;
    }
    case QEvent::Leave:
        m_output->viewport()->setCursor(Qt::IBeamCursor);
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void WorldTab::showContextMenu(const QPoint &pos)
{
    QMenu *menu = m_output->createStandardContextMenu(pos);
    const QUrl url = linkAt(pos);
    if (!url.isEmpty()) {
        QAction *first = menu->actions().value(0);
        QAction *open = new QAction(tr("&Open Link"), menu);
        connect(open, &QAction::triggered, this, [this, url] { openLink(url); });
        QAction *copy = new QAction(tr("Copy &Link Address"), menu);
        connect(copy, &QAction::triggered, this,
                [url] { QApplication::clipboard()->setText(url.toString()); });
        menu->insertAction(first, open);
        menu->insertAction(first, copy);
        menu->insertSeparator(first);
    }
    // the selected words (a double click selects one) can be highlighted
    const QString text = m_output->textCursor().selectedText().trimmed();
    if (!text.isEmpty() && text.size() <= 200 && !text.contains(QChar::ParagraphSeparator)) {
        QString shown = text.size() > 30 ? text.left(29) + QChar(0x2026) : text;
        shown.replace(QLatin1Char('&'), QLatin1String("&&"));
        menu->addSeparator();
        // one word may be a name: send what's typed next to them
        const bool name = text.size() <= 40
            && std::none_of(text.cbegin(), text.cend(),
                            [](QChar ch) { return ch.isSpace() || ch == QLatin1Char('='); });
        if (name && !m_world.isEmpty()) {
            QAction *whisper = menu->addAction(tr("&Whisper to %1").arg(shown));
            whisper->setObjectName(QStringLiteral("whisperTo"));
            connect(whisper, &QAction::triggered, this,
                    [this, text] { sendTo(InputFormats::Whisper, text); });
            QAction *page = menu->addAction(tr("&Page %1").arg(shown));
            page->setObjectName(QStringLiteral("pageTo"));
            connect(page, &QAction::triggered, this, [this, text] { sendTo(InputFormats::Page, text); });
        }
        QAction *hl = menu->addAction(tr("&Highlight \"%1\"").arg(shown));
        hl->setObjectName(QStringLiteral("highlightText"));
        connect(hl, &QAction::triggered, this, [this, text] { emit highlightRequested(text); });
    }
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(m_output->viewport()->mapToGlobal(pos));
}

// ---- spelling ----

void WorldTab::setSpelling(SpellChecker *spell, bool asYouType)
{
    m_spell = spell;
    if (!m_spellHighlighter) {
        m_spellHighlighter = new SpellHighlighter(m_input->document(), spell, m_style->misspelled());
        connect(spell, &SpellChecker::dictionaryChanged, m_spellHighlighter,
                &QSyntaxHighlighter::rehighlight);
    }
    m_spellHighlighter->setEnabled(asYouType);
}

void WorldTab::setSpellCheckAsYouType(bool on)
{
    if (m_spellHighlighter)
        m_spellHighlighter->setEnabled(on);
}

bool WorldTab::spellCheckAsYouType() const
{
    return m_spellHighlighter && m_spellHighlighter->isEnabled();
}

void WorldTab::showInputMenu(const QPoint &pos)
{
    QMenu *menu = m_input->createStandardContextMenu(pos);
#ifndef Q_OS_MACOS
    // its "Ctrl+A" isn't so here: that goes to the start
    if (auto *all = menu->findChild<QAction *>(QStringLiteral("select-all")))
        all->setText(all->text().section(QLatin1Char('\t'), 0, 0));
#endif
    // the misspelled word under the pointer, when words are being marked
    const QTextCursor at = m_input->cursorForPosition(pos);
    const QTextBlock block = at.block();
    const int inBlock = at.position() - block.position();
    SpellChecker::Word bad;
    if (spellCheckAsYouType() && m_spell->isReady()) {
        const auto words = m_spell->misspelled(block.text());
        for (const auto &w : words)
            if (inBlock >= w.start && inBlock <= w.start + w.length)
                bad = w;
    }
    if (!bad.text.isEmpty()) {
        const int start = block.position() + bad.start, length = bad.length;
        QAction *first = menu->actions().value(0);
        const QStringList suggestions = m_spell->suggest(bad.text);
        for (const QString &s : suggestions) {
            QAction *a = new QAction(s, menu);
            connect(a, &QAction::triggered, this, [this, start, length, s] {
                QTextCursor c(m_input->document());
                c.setPosition(start);
                c.setPosition(start + length, QTextCursor::KeepAnchor);
                c.insertText(s);
            });
            menu->insertAction(first, a);
        }
        if (suggestions.isEmpty()) {
            QAction *none = new QAction(tr("No suggestions"), menu);
            none->setEnabled(false);
            menu->insertAction(first, none);
        }
        menu->insertSeparator(first);
        const QString word = bad.text;
        QAction *add = new QAction(tr("&Add to Dictionary"), menu);
        add->setObjectName(QStringLiteral("addToDictionary"));
        connect(add, &QAction::triggered, this, [this, word] { m_spell->addToDictionary(word); });
        QAction *ignore = new QAction(tr("I&gnore All"), menu);
        connect(ignore, &QAction::triggered, this, [this, word] { m_spell->ignore(word); });
        menu->insertAction(first, add);
        menu->insertAction(first, ignore);
        menu->insertSeparator(first);
    }
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(m_input->viewport()->mapToGlobal(pos));
}
