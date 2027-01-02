// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "inputformatsdialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

InputFormatsDialog::InputFormatsDialog(const InputFormats &formats, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Input Formats"));
    auto *intro = new QLabel(tr("What the world receives for each way of sending a line. "
                                "{text} is what you typed, {to} the names in the To box."));
    intro->setWordWrap(true);
    m_say = new QLineEdit;
    m_whisper = new QLineEdit;
    m_page = new QLineEdit;
    m_pageMail = new QLineEdit;
    m_spoof = new QLineEdit;
    m_shout = new QLineEdit;
    m_ooc = new QLineEdit;
    m_limit = new QSpinBox;
    m_limit->setRange(16, 1 << 20);
    m_limit->setSuffix(tr(" bytes"));
    m_limit->setToolTip(tr("The longest line the server takes. The input turns red at it."));

    auto *form = new QFormLayout;
    form->addRow(tr("&Say:"), m_say);
    form->addRow(tr("&Whisper:"), m_whisper);
    form->addRow(tr("&Page:"), m_page);
    form->addRow(tr("Page &mail:"), m_pageMail);
    form->addRow(tr("Sp&oof:"), m_spoof);
    form->addRow(tr("S&hout:"), m_shout);
    form->addRow(tr("OO&C:"), m_ooc);
    form->addRow(tr("Line &limit:"), m_limit);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel
                                         | QDialogButtonBox::RestoreDefaults);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this,
            [this] { load(InputFormats()); });

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addLayout(form);
    layout->addWidget(buttons);
    load(formats);
    resize(480, sizeHint().height());
}

void InputFormatsDialog::load(const InputFormats &f)
{
    m_say->setText(f.say);
    m_whisper->setText(f.whisper);
    m_page->setText(f.page);
    m_pageMail->setText(f.pageMail);
    m_spoof->setText(f.spoof);
    m_shout->setText(f.shout);
    m_ooc->setText(f.ooc);
    m_limit->setValue(f.limit);
}

InputFormats InputFormatsDialog::formats() const
{
    InputFormats f;
    // a template without {text} would drop what was typed
    auto take = [](const QLineEdit *e, const QString &dflt) {
        const QString t = e->text();
        return t.contains(QStringLiteral("{text}")) ? t : dflt;
    };
    const InputFormats d;
    f.say = take(m_say, d.say);
    f.whisper = take(m_whisper, d.whisper);
    f.page = take(m_page, d.page);
    f.pageMail = take(m_pageMail, d.pageMail);
    f.spoof = take(m_spoof, d.spoof);
    f.shout = take(m_shout, d.shout);
    f.ooc = take(m_ooc, d.ooc);
    f.limit = m_limit->value();
    return f;
}
