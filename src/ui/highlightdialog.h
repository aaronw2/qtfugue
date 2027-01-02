// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/highlightrule.h"

#include <QDialog>

#include <functional>

class ColorButton;
class QCheckBox;
class QComboBox;
class WorldCombo;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class RulePreview;
class TfStyle;

// Regular-expression highlight rules: a list, an editor for the selected
// rule, and a box to try it on sample text.
class HighlightDialog : public QDialog {
    Q_OBJECT
public:
    // tfrcPath: the .tfrc rules can be saved in, or empty for none
    HighlightDialog(const QList<HighlightRule> &rules, const QStringList &worlds,
                    const TfStyle *style, const QString &tfrcPath = QString(),
                    QWidget *parent = nullptr);
    ~HighlightDialog() override;

    QList<HighlightRule> rules() const { return m_rules; }
    // after Apply: the rules as saved (the .tfrc's lines may have moved)
    void setRules(const QList<HighlightRule> &rules);

    // The sounds a rule can play, a note about where they are, and how to
    // hear one
    void setSounds(const QStringList &sounds, const QString &note,
                   std::function<void(const QString &, int volume)> play);

    // Saves and applies the rules (Apply and OK); returns false, keeping
    // the dialog open, when it couldn't.
    void setApplier(std::function<bool(const QList<HighlightRule> &)> apply) { m_apply = std::move(apply); }

private:
    void addRule();
    void removeRule();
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
    QPushButton *m_add, *m_remove;
    QString m_tfrcPath;
    std::function<bool(const QList<HighlightRule> &)> m_apply;
    QWidget *m_editor;
    QLineEdit *m_pattern;
    QCheckBox *m_ignoreCase;
    QSpinBox *m_priority;
    QCheckBox *m_inTfrc;
    QComboBox *m_part;
    ColorButton *m_fg, *m_bg;
    QCheckBox *m_bold, *m_underline;
    WorldCombo *m_world;
    QComboBox *m_sound;
    QSpinBox *m_soundVolume;
    QPushButton *m_playSound;
    std::function<void(const QString &, int)> m_play;
    QLabel *m_problem;
    QPlainTextEdit *m_sample;
    QLabel *m_matches;
    RulePreview *m_preview;
    QDialogButtonBox *m_buttons;
};
