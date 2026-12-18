// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/inputformat.h"

#include <QDialog>

class QLineEdit;
class QSpinBox;

// The commands a say, whisper, page, spoof or shout is sent as, and the line limit.
class InputFormatsDialog : public QDialog {
    Q_OBJECT
public:
    explicit InputFormatsDialog(const InputFormats &formats, QWidget *parent = nullptr);
    InputFormats formats() const;

private:
    void load(const InputFormats &f);
    QLineEdit *m_say, *m_whisper, *m_page, *m_spoof, *m_shout;
    QSpinBox *m_limit;
};
