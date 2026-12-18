// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "watchfordialog.h"
#include "colorbutton.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

WatchforDialog::WatchforDialog(const Watchfor &watchfor, const TfStyle *style, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Watchfor Names"));
    auto *intro = new QLabel(tr("On worlds with a watchfor command, the names on your watchfor "
                                "list are highlighted wherever they appear. QtFugue asks for the "
                                "list (wf #list) after you log in, and follows it whenever you "
                                "list it yourself."));
    intro->setWordWrap(true);
    m_enabled = new QCheckBox(tr("&Highlight names on the watchfor list"));
    m_enabled->setObjectName(QStringLiteral("watchforEnabled"));
    m_fg = new ColorButton(style, tr("Unchanged"));
    m_fg->setObjectName(QStringLiteral("watchforColor"));
    m_bg = new ColorButton(style, tr("None"));
    m_bold = new QCheckBox(tr("&Bold"));
    m_underline = new QCheckBox(tr("U&nderline"));
    auto *style2 = new QHBoxLayout;
    style2->addWidget(m_bold);
    style2->addWidget(m_underline);
    style2->addStretch();

    auto *form = new QFormLayout;
    form->addRow(QString(), m_enabled);
    form->addRow(tr("&Colour:"), m_fg);
    form->addRow(tr("Bac&kground:"), m_bg);
    form->addRow(QString(), style2);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel
                                         | QDialogButtonBox::RestoreDefaults);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this,
            [this] { load(Watchfor()); });
    connect(m_enabled, &QCheckBox::toggled, this, &WatchforDialog::updateEnabled);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addLayout(form);
    layout->addWidget(buttons);
    load(watchfor);
    resize(480, sizeHint().height());
}

void WatchforDialog::load(const Watchfor &w)
{
    m_enabled->setChecked(w.enabled);
    m_fg->setColor(w.foreground);
    m_bg->setColor(w.background);
    m_bold->setChecked(w.bold);
    m_underline->setChecked(w.underline);
    updateEnabled();
}

void WatchforDialog::updateEnabled()
{
    const bool on = m_enabled->isChecked();
    for (QWidget *w : {static_cast<QWidget *>(m_fg), static_cast<QWidget *>(m_bg),
                       static_cast<QWidget *>(m_bold), static_cast<QWidget *>(m_underline)})
        w->setEnabled(on);
}

Watchfor WatchforDialog::watchfor() const
{
    Watchfor w;
    w.enabled = m_enabled->isChecked();
    w.foreground = m_fg->color();
    w.background = m_bg->color();
    w.bold = m_bold->isChecked();
    w.underline = m_underline->isChecked();
    return w;
}
