// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "buttonsdialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

ButtonsDialog::ButtonsDialog(const QList<CommandButton> &buttons, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Command Buttons"));
    auto *intro = new QLabel(tr("Each button sends its command to the world in the current "
                                "tab, as if you typed it. Separate several commands with "
                                "%; as in tf, or use a tf macro."));
    intro->setWordWrap(true);

    m_table = new QTableWidget(0, 2);
    m_table->setHorizontalHeaderLabels({tr("Label"), tr("Command")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAccessibleName(tr("Buttons"));

    auto *add = new QPushButton(tr("&Add"));
    m_remove = new QPushButton(tr("&Remove"));
    m_up = new QPushButton(tr("Move &Up"));
    m_down = new QPushButton(tr("Move &Down"));
    auto *row = new QHBoxLayout;
    row->addWidget(add);
    row->addWidget(m_remove);
    row->addStretch(1);
    row->addWidget(m_up);
    row->addWidget(m_down);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addWidget(m_table, 1);
    layout->addLayout(row);
    layout->addWidget(box);

    for (const CommandButton &b : buttons)
        addRow(b);

    connect(add, &QPushButton::clicked, this, [this] {
        addRow(CommandButton());
        m_table->setCurrentCell(m_table->rowCount() - 1, 0);
        m_table->editItem(m_table->item(m_table->rowCount() - 1, 0));
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        if (m_table->currentRow() >= 0)
            m_table->removeRow(m_table->currentRow());
        updateButtons();
    });
    connect(m_up, &QPushButton::clicked, this, [this] { move(-1); });
    connect(m_down, &QPushButton::clicked, this, [this] { move(1); });
    connect(m_table, &QTableWidget::currentCellChanged, this, &ButtonsDialog::updateButtons);
    connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateButtons();
    resize(520, 400);
}

void ButtonsDialog::addRow(const CommandButton &b)
{
    const int r = m_table->rowCount();
    m_table->insertRow(r);
    m_table->setItem(r, 0, new QTableWidgetItem(b.label));
    m_table->setItem(r, 1, new QTableWidgetItem(b.command));
    updateButtons();
}

void ButtonsDialog::move(int delta)
{
    const int r = m_table->currentRow(), to = r + delta;
    if (r < 0 || to < 0 || to >= m_table->rowCount())
        return;
    for (int c = 0; c < 2; ++c) {
        QTableWidgetItem *a = m_table->takeItem(r, c), *b = m_table->takeItem(to, c);
        m_table->setItem(r, c, b);
        m_table->setItem(to, c, a);
    }
    m_table->setCurrentCell(to, m_table->currentColumn());
}

void ButtonsDialog::updateButtons()
{
    const int r = m_table->currentRow();
    m_remove->setEnabled(r >= 0);
    m_up->setEnabled(r > 0);
    m_down->setEnabled(r >= 0 && r < m_table->rowCount() - 1);
}

QList<CommandButton> ButtonsDialog::buttons() const
{
    QList<CommandButton> out;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        CommandButton b;
        b.label = m_table->item(r, 0) ? m_table->item(r, 0)->text().trimmed() : QString();
        b.command = m_table->item(r, 1) ? m_table->item(r, 1)->text().trimmed() : QString();
        if (b.command.isEmpty())
            continue;
        if (b.label.isEmpty())
            b.label = b.command;
        out << b;
    }
    return out;
}
