// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/inputformat.h"
#include "engine/styledline.h"

#include <QPlainTextEdit>
#include <QStringList>
#include <QUrl>
#include <QWidget>

#include <memory>

class QButtonGroup;
class QComboBox;
class QLabel;
class QSplitter;
class Scrollback;
class SearchBar;
class SpellChecker;
class SpellHighlighter;
class TfStyle;

// Where lines are typed: a few lines high, wrapping.  Enter sends,
// Shift+Enter starts a new line (each line is sent on its own).  As in tf:
// Up/Down on the first/last line and Ctrl+P/Ctrl+N anywhere go back and
// forward through the lines sent; Alt+P/Alt+N find earlier/later ones
// starting with what was typed.  Ctrl+A, E, B, D, K, U, W, T and Alt+B, F, D
// edit as in tf and bash; on macOS that is the Control key, not Command.
class InputHistory;
class InputBox : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit InputBox(QWidget *parent = nullptr);
    void setVisibleLines(int lines);
    void setHistory(InputHistory *history) { m_history = history; }
    int visibleLines() const { return m_lines; }

signals:
    void submitted(const QString &text);
    void pageKey(int key);	// Page Up/Down, for the output view

protected:
    void keyPressEvent(QKeyEvent *event) override;
    bool event(QEvent *event) override;
    QSize sizeHint() const override;

private:
    void recall(const QString &text);
    bool editKey(const QKeyEvent *event, bool act);	// one of tf's editing keys?

    InputHistory *m_history = nullptr;
    QString m_searchPrefix;
    bool m_searching = false;	// Alt+P/Alt+N in a row use one prefix
    bool m_recalling = false;
    int m_lines = 4;
};

// One tab: a world's output, its prompt, and where to type.
// world() is "" for tf's own tab.
class QCheckBox;

class WorldTab : public QWidget {
    Q_OBJECT
public:
    enum State { NotConnected, Connecting, Connected };
    static constexpr int MaxLines = 20000;	// output kept, on screen and on disk

    WorldTab(const QString &world, const TfStyle *style, const InputFormats *formats,
             QWidget *parent = nullptr);
    ~WorldTab() override;

    QString world() const { return m_world; }
    State state() const { return m_state; }
    void setState(State state) { m_state = state; }

    // save: keep it in the world's saved history
    void appendLine(const StyledLine &line, bool save = true);
    void appendNote(const QString &text);	// QtFugue's own, gray, not saved
    // Shows the output saved in earlier runs; returns the number of lines.
    int loadHistory(int maxLines);
    void clearHistory();	// the view and the saved history
    void openSearch();
    SearchBar *searchBar() const { return m_search; }
    void setPrompt(const StyledLine &prompt);
    void clearOutput();
    void focusInput();
    void applyStyle();
    void applyTheme();	// the style's colours changed: show the text there in them
    void formatsChanged();	// the input formats or limit changed
    QPlainTextEdit *output() const { return m_output; }
    InputBox *input() const { return m_input; }

    // Spelling in the input box: misspelled words underlined as they are
    // typed (when asYouType), with suggestions in the box's context menu.
    // spell is shared by the tabs and outlives them.
    void setSpelling(SpellChecker *spell, bool asYouType);
    void setSpellCheckAsYouType(bool on);
    bool spellCheckAsYouType() const;

    InputFormats::Mode mode() const;
    void setMode(InputFormats::Mode mode);
    void chooseMode(InputFormats::Mode mode);	// and focus what's typed next
    QString target() const;
    void setTarget(const QString &target);

    // The web link at a point in the output view's viewport, if any.
    QUrl linkAt(const QPoint &pos) const;

    // Character cells that fit in the output view.
    QSize cells() const;

signals:
    void lineEntered(const QString &world, const QString &line);
    void highlightRequested(const QString &text);	// from the output's context menu

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool typedInOutput(QKeyEvent *event);	// true: the input box took it
    void markLinks();	// in the last line added
    QTextCharFormat linkFormat(const QString &address) const;
    void sendTo(InputFormats::Mode mode, const QString &target);	// what is typed next
    void openLink(const QUrl &url);
    void showContextMenu(const QPoint &pos);
    void showInputMenu(const QPoint &pos);
    void submit(const QString &text);
    void updateLength();
    void showOverLimit();	// the counter and text in red, or not
    void updateTarget();
    InputFormats::Mode sendMode() const;	// mode(), or PageMail
    void scrollPage(int key);

    QString m_world;
    const TfStyle *m_style;
    const InputFormats *m_formats;
    State m_state = NotConnected;
    QSplitter *m_splitter;
    QPlainTextEdit *m_output;
    SearchBar *m_search;
    std::unique_ptr<Scrollback> m_scrollback;
    std::unique_ptr<InputHistory> m_inputHistory;
    QLabel *m_prompt;
    StyledLine m_promptLine;
    QWidget *m_modeRow;	// the radio buttons, one per way of sending
    QButtonGroup *m_mode;
    QLabel *m_targetLabel;
    QComboBox *m_target;
    QCheckBox *m_mail;	// pages are left as mail
    QLabel *m_length;
    InputBox *m_input;
    SpellChecker *m_spell = nullptr;
    SpellHighlighter *m_spellHighlighter = nullptr;
    bool m_overLimit = false;
    QPoint m_pressPos;	// where the mouse went down in the output
    QUrl m_pressLink;
};
