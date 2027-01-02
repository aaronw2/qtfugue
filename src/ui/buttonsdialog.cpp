// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "buttonsdialog.h"

#include "worldcombo.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
enum Column { Label, Command, Key, World, Columns };
constexpr int KeyRole = Qt::UserRole;	// the key, as settings hold it
constexpr int WorldRole = Qt::UserRole;	// the world, empty for all
} // namespace

ButtonsDialog::ButtonsDialog(const QList<CommandButton> &buttons, const QList<HotKeyEdit::Used> &used,
                             const QStringList &worlds, QWidget *parent)
    : QDialog(parent), m_used(used)
{
    setWindowTitle(tr("Command Buttons"));
    auto *intro = new QLabel(tr("Each button sends its command to the world in the current "
                                "tab, as if you typed it. Separate several commands with "
                                "%; as in tf, or use a tf macro. A key presses its "
                                "button, also when the buttons are hidden. A button for one world "
                                "shows only in that world's tab."));
    intro->setWordWrap(true);

    m_table = new QTableWidget(0, Columns);
    m_table->setHorizontalHeaderLabels({tr("Label"), tr("Command"), tr("Key"), tr("World")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(Command, QHeaderView::Stretch);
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

    m_key = new HotKeyEdit;
    m_key->setObjectName(QStringLiteral("key"));
    m_world = new WorldCombo(worlds);
    m_world->setObjectName(QStringLiteral("world"));
    auto *selected = new QFormLayout;
    selected->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    selected->addRow(tr("&Key for the selected button:"), m_key);
    selected->addRow(tr("&World it is for:"), m_world);
    m_problem = new QLabel;
    m_problem->setObjectName(QStringLiteral("problem"));
    m_problem->setWordWrap(true);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addWidget(m_table, 1);
    layout->addLayout(row);
    layout->addLayout(selected);
    layout->addWidget(m_problem);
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
    connect(m_key, &QKeySequenceEdit::keySequenceChanged, this, &ButtonsDialog::keyChanged);
    connect(m_world, &QComboBox::editTextChanged, this, &ButtonsDialog::worldChanged);
    connect(box, &QDialogButtonBox::accepted, this, [this] {
        if (checkAll())
            accept();
    });
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateButtons();
    resize(600, 480);
}

void ButtonsDialog::addRow(const CommandButton &b)
{
    const int r = m_table->rowCount();
    m_table->insertRow(r);
    m_table->setItem(r, 0, new QTableWidgetItem(b.label));
    m_table->setItem(r, 1, new QTableWidgetItem(b.command));
    auto *key = new QTableWidgetItem(HotKeyEdit::fromSetting(b.key).toString(QKeySequence::NativeText));
    key->setData(KeyRole, b.key);
    key->setFlags(key->flags() & ~Qt::ItemIsEditable);	// set below the table
    m_table->setItem(r, Key, key);
    auto *world = new QTableWidgetItem(b.world.isEmpty() ? tr("All worlds") : b.world);
    world->setData(WorldRole, b.world);
    world->setFlags(world->flags() & ~Qt::ItemIsEditable);
    m_table->setItem(r, World, world);
    updateButtons();
}

void ButtonsDialog::move(int delta)
{
    const int r = m_table->currentRow(), to = r + delta;
    if (r < 0 || to < 0 || to >= m_table->rowCount())
        return;
    for (int c = 0; c < Columns; ++c) {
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
    const QTableWidgetItem *key = r >= 0 ? m_table->item(r, Key) : nullptr;
    m_key->setEnabled(r >= 0);
    const QSignalBlocker quiet(m_key);
    m_key->setKeySequence(key ? HotKeyEdit::fromSetting(key->data(KeyRole).toString()) : QKeySequence());
    m_world->setEnabled(r >= 0);
    const QSignalBlocker quietToo(m_world);
    const QTableWidgetItem *world = r >= 0 ? m_table->item(r, World) : nullptr;
    m_world->setWorld(world ? world->data(WorldRole).toString() : QString());
    m_problem->setText(keyProblem(r));
}

void ButtonsDialog::worldChanged()
{
    const int r = m_table->currentRow();
    if (r < 0)
        return;
    const QString world = m_world->world();
    m_table->item(r, World)->setText(world.isEmpty() ? tr("All worlds") : world);
    m_table->item(r, World)->setData(WorldRole, world);
    m_problem->setText(keyProblem(r));
}

void ButtonsDialog::keyChanged(const QKeySequence &key)
{
    const int r = m_table->currentRow();
    if (r < 0)
        return;
    m_table->item(r, Key)->setText(key.toString(QKeySequence::NativeText));
    m_table->item(r, Key)->setData(KeyRole, HotKeyEdit::toSetting(key));
    m_problem->setText(keyProblem(r));
}

QString ButtonsDialog::keyProblem(int row) const
{
    if (row < 0 || !m_table->item(row, World))
        return QString();
    auto key = [this](int r) { return HotKeyEdit::fromSetting(m_table->item(r, Key)->data(KeyRole).toString()); };
    auto world = [this](int r) { return m_table->item(r, World)->data(WorldRole).toString(); };
    QList<HotKeyEdit::Used> used = m_used;
    for (int r = 0; r < m_table->rowCount(); ++r)
        if (r != row)
            used.append({key(r), tr("the button %1").arg(m_table->item(r, Label)->text()), true, world(r)});
    return HotKeyEdit::problem(key(row), used, world(row));
}

bool ButtonsDialog::checkAll()
{
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QString p = keyProblem(r);
        if (p.isEmpty())
            continue;
        m_table->setCurrentCell(r, Key);
        QMessageBox::warning(this, tr("Command Buttons"),
                             tr("%1 can't be saved: %2").arg(m_table->item(r, Label)->text(), p));
        return false;
    }
    return true;
}

QList<CommandButton> ButtonsDialog::buttons() const
{
    QList<CommandButton> out;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        CommandButton b;
        b.label = m_table->item(r, 0) ? m_table->item(r, 0)->text().trimmed() : QString();
        b.command = m_table->item(r, 1) ? m_table->item(r, 1)->text().trimmed() : QString();
        b.key = m_table->item(r, Key)->data(KeyRole).toString();
        b.world = m_table->item(r, World)->data(WorldRole).toString();
        if (b.command.isEmpty())
            continue;
        if (b.label.isEmpty())
            b.label = b.command;
        out << b;
    }
    return out;
}
