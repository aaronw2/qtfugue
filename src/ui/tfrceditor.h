// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/tfhelp.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTextBrowser;
class QTimer;
class TfrcFile;
class TfStyle;

// The tfrc as text, with tf's help beside it: the help follows the word
// at the cursor (/def, /addworld, hiliteattr...), and F1 asks for it.
class TfrcEditor : public QDialog {
    Q_OBJECT
public:
    // tfrc: the file as read (its save place set); helpFile: tf-help
    TfrcEditor(TfrcFile *tfrc, const TfStyle *style, const QString &helpFile,
               QWidget *parent = nullptr);

    void showTopic(const QString &name);	// "" for the word at the cursor
    QString topic() const { return m_topic; }

    void accept() override;
    void reject() override;

private:
    QString wordAtCursor() const;

    TfrcFile *m_tfrc;
    TfHelp m_help;
    QPlainTextEdit *m_edit;
    QLineEdit *m_lookup;
    QLabel *m_helpTitle;
    QTextBrowser *m_helpText;
    QTimer *m_follow;
    QString m_topic;
};
