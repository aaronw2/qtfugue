// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/highlightrule.h"

#include <QDialog>

class ColorButton;
class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class RulePreview;
class TfStyle;

// Regular-expression highlight rules: a list, an editor for the selected
// rule, and a box to try it on sample text.
class HighlightDialog : public QDialog {
    Q_OBJECT
public:
    HighlightDialog(const QList<HighlightRule> &rules, const QStringList &worlds,
                    const TfStyle *style, QWidget *parent = nullptr);
    ~HighlightDialog() override;

    QList<HighlightRule> rules() const { return m_rules; }

signals:
    void applied(const QList<HighlightRule> &rules);

private:
    void addRule();
    void removeRule();
    void moveRule(int delta);
    void select(int row);
    void loadEditor();
    void editorChanged();
    void refreshItem(int row);
    void refreshPreview();
    void countMatches();
    bool checkAll();

    QList<HighlightRule> m_rules;
    const TfStyle *m_style;
    int m_current = -1;
    bool m_loading = false;
    bool m_recolouring = false;

    QListWidget *m_list;
    QPushButton *m_add, *m_remove, *m_up, *m_down;
    QWidget *m_editor;
    QLineEdit *m_pattern;
    QCheckBox *m_ignoreCase;
    QComboBox *m_part;
    ColorButton *m_fg, *m_bg;
    QCheckBox *m_bold, *m_underline;
    QComboBox *m_world;
    QLabel *m_problem;
    QPlainTextEdit *m_sample;
    QLabel *m_matches;
    RulePreview *m_preview;
    QDialogButtonBox *m_buttons;
};
