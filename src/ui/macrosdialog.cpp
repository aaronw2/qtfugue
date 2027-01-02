// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "macrosdialog.h"

#include "tfstyle.h"
#include "worldcombo.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

MacrosDialog::MacrosDialog(const QList<CommandMacro> &macros, const TfStyle *style,
                           const QList<HotKeyEdit::Used> &used, const QStringList &worlds,
                           QWidget *parent)
    : QDialog(parent), m_macros(macros), m_used(used)
{
    setWindowTitle(tr("Macros"));

    auto *intro = new QLabel(tr(
        "A macro sends its commands to the world in the current tab one at a time, waiting "
        "between them, and stops early when one of its stop words shows up in that world's "
        "output (a friend's name, say). Run one from the Macros menu or the command buttons; "
        "run it again, or choose Macros › Stop Macro, to stop it. A macro for one world shows "
        "only in that world's tab. Changes apply from a "
        "macro's next run."));
    intro->setWordWrap(true);

    // ---- the list ----
    m_list = new QListWidget;
    m_list->setAccessibleName(tr("Macros"));
    m_add = new QPushButton(tr("&Add"));
    m_add->setObjectName(QStringLiteral("add"));
    m_remove = new QPushButton(tr("&Remove"));
    m_up = new QPushButton(tr("Move &Up"));
    m_down = new QPushButton(tr("Move &Down"));
    auto *listButtons = new QHBoxLayout;
    listButtons->addWidget(m_add);
    listButtons->addWidget(m_remove);
    listButtons->addStretch(1);
    listButtons->addWidget(m_up);
    listButtons->addWidget(m_down);
    auto *listSide = new QVBoxLayout;
    listSide->addWidget(m_list, 1);
    listSide->addLayout(listButtons);

    // ---- the editor ----
    m_name = new QLineEdit;
    m_name->setObjectName(QStringLiteral("name"));
    m_commands = new QPlainTextEdit;
    m_commands->setObjectName(QStringLiteral("commands"));
    m_commands->setFont(style->font());
    m_commands->setTabChangesFocus(true);
    m_commands->setPlaceholderText(tr("One command per line, for example:\nnorth\nnorth\neast\nlook"));
    m_delay = new QDoubleSpinBox;
    m_delay->setObjectName(QStringLiteral("delay"));
    m_delay->setRange(CommandMacros::MinDelay, CommandMacros::MaxDelay);
    m_delay->setDecimals(1);
    m_delay->setSingleStep(0.5);
    m_delay->setSuffix(tr(" seconds"));
    m_stopWords = new QPlainTextEdit;
    m_stopWords->setObjectName(QStringLiteral("stopWords"));
    m_stopWords->setFont(style->font());
    m_stopWords->setTabChangesFocus(true);
    m_stopWords->setPlaceholderText(tr("Stop when one of these shows up in the world's output: "
                                       "one per line, for example a friend's name."));
    m_regex = new QCheckBox(tr("Regular e&xpressions"));
    m_regex->setObjectName(QStringLiteral("regex"));
    m_regex->setToolTip(tr("Off: each line is a word, matched as a whole word in any case. "
                           "On: each line is a regular expression, as in Highlights, which "
                           "ignores case unless it has a capital letter."));
    m_onButtonBar = new QCheckBox(tr("Sho&w with the command buttons"));
    m_onButtonBar->setObjectName(QStringLiteral("onButtonBar"));
    m_key = new HotKeyEdit;
    m_key->setObjectName(QStringLiteral("key"));
    m_world = new WorldCombo(worlds);
    m_world->setObjectName(QStringLiteral("world"));
    m_problem = new QLabel;
    m_problem->setObjectName(QStringLiteral("problem"));
    m_problem->setWordWrap(true);
    {
        QPalette pal = m_problem->palette();
        pal.setColor(QPalette::WindowText, style->warning());
        m_problem->setPalette(pal);
    }

    auto *form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    form->addRow(tr("&Commands:"), m_commands);
    form->addRow(tr("Wai&t between commands:"), m_delay);
    form->addRow(tr("&Stop words:"), m_stopWords);
    form->addRow(QString(), m_regex);
    form->addRow(QString(), m_onButtonBar);
    form->addRow(tr("&Key:"), m_key);
    form->addRow(tr("W&orld:"), m_world);
    form->addRow(QString(), m_problem);
    m_editor = new QWidget;
    m_editor->setLayout(form);
    form->setContentsMargins(0, 0, 0, 0);

    auto *columns = new QHBoxLayout;
    columns->addLayout(listSide, 2);
    columns->addWidget(m_editor, 3);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addLayout(columns, 1);
    layout->addWidget(buttons);

    for (int i = 0; i < m_macros.size(); ++i) {
        m_list->addItem(QString());
        refreshItem(i);
    }

    connect(m_add, &QPushButton::clicked, this, &MacrosDialog::addMacro);
    connect(m_remove, &QPushButton::clicked, this, &MacrosDialog::removeMacro);
    connect(m_up, &QPushButton::clicked, this, [this] { move(-1); });
    connect(m_down, &QPushButton::clicked, this, [this] { move(1); });
    connect(m_list, &QListWidget::currentRowChanged, this, &MacrosDialog::select);
    connect(m_name, &QLineEdit::textChanged, this, &MacrosDialog::editorChanged);
    connect(m_commands, &QPlainTextEdit::textChanged, this, &MacrosDialog::editorChanged);
    connect(m_delay, &QDoubleSpinBox::valueChanged, this, &MacrosDialog::editorChanged);
    connect(m_stopWords, &QPlainTextEdit::textChanged, this, &MacrosDialog::editorChanged);
    connect(m_regex, &QCheckBox::toggled, this, &MacrosDialog::editorChanged);
    connect(m_onButtonBar, &QCheckBox::toggled, this, &MacrosDialog::editorChanged);
    connect(m_key, &QKeySequenceEdit::keySequenceChanged, this, &MacrosDialog::editorChanged);
    connect(m_world, &QComboBox::editTextChanged, this, &MacrosDialog::editorChanged);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (checkAll())
            accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    if (!m_macros.isEmpty())
        m_list->setCurrentRow(0);
    else
        select(-1);
    resize(760, 520);
}

void MacrosDialog::refreshItem(int row)
{
    const CommandMacro &m = m_macros.at(row);
    QString text = m.name.trimmed().isEmpty() ? tr("(new macro)") : m.name.trimmed();
    if (!m.world.isEmpty())
        text += QStringLiteral("   ") + tr("(%1)").arg(m.world);
    if (m.onButtonBar)
        text += QStringLiteral("   ") + tr("(command buttons)");
    m_list->item(row)->setText(text);
    m_list->item(row)->setToolTip(problem(row));
}

void MacrosDialog::addMacro()
{
    m_macros.append(CommandMacro());
    m_list->addItem(QString());
    refreshItem(int(m_macros.size()) - 1);
    m_list->setCurrentRow(int(m_macros.size()) - 1);
    m_name->setFocus();
}

void MacrosDialog::removeMacro()
{
    const int row = m_current;
    if (row < 0)
        return;
    m_current = -1;	// don't write the editor back into the next macro
    m_macros.removeAt(row);
    delete m_list->takeItem(row);
    if (m_macros.isEmpty())
        select(-1);
    else
        m_list->setCurrentRow(qMin(row, int(m_macros.size()) - 1));
}

void MacrosDialog::move(int delta)
{
    const int row = m_current, to = row + delta;
    if (row < 0 || to < 0 || to >= m_macros.size())
        return;
    m_macros.swapItemsAt(row, to);
    refreshItem(row);
    refreshItem(to);
    m_list->setCurrentRow(to);
}

void MacrosDialog::select(int row)
{
    m_current = (row >= 0 && row < m_macros.size()) ? row : -1;
    m_editor->setEnabled(m_current >= 0);
    m_remove->setEnabled(m_current >= 0);
    m_up->setEnabled(m_current > 0);
    m_down->setEnabled(m_current >= 0 && m_current < m_macros.size() - 1);
    loadEditor();
}

void MacrosDialog::loadEditor()
{
    m_loading = true;
    const CommandMacro m = m_current >= 0 ? m_macros.at(m_current) : CommandMacro();
    m_name->setText(m.name);
    m_commands->setPlainText(m.commands);
    m_delay->setValue(m.delay);
    m_stopWords->setPlainText(m.stopWords);
    m_regex->setChecked(m.regex);
    m_onButtonBar->setChecked(m.onButtonBar);
    m_key->setKeySequence(HotKeyEdit::fromSetting(m.key));
    m_world->setWorld(m.world);
    m_loading = false;
    refreshProblem();
}

void MacrosDialog::editorChanged()
{
    if (m_loading || m_current < 0)
        return;
    CommandMacro &m = m_macros[m_current];
    m.name = m_name->text();
    m.commands = m_commands->toPlainText();
    m.delay = m_delay->value();
    m.stopWords = m_stopWords->toPlainText();
    m.regex = m_regex->isChecked();
    m.onButtonBar = m_onButtonBar->isChecked();
    m.key = HotKeyEdit::toSetting(m_key->keySequence());
    m.world = m_world->world();
    for (int i = 0; i < m_macros.size(); ++i)	// a name can clash with another's
        refreshItem(i);
    refreshProblem();
}

QString MacrosDialog::problem(int index) const
{
    const QString p = CommandMacros::problem(m_macros, index);
    if (!p.isEmpty())
        return p;
    QList<HotKeyEdit::Used> used = m_used;
    for (int i = 0; i < m_macros.size(); ++i)
        if (i != index)
            used.append({HotKeyEdit::fromSetting(m_macros.at(i).key),
                         tr("the macro %1").arg(m_macros.at(i).name.trimmed()), true, m_macros.at(i).world});
    return HotKeyEdit::problem(HotKeyEdit::fromSetting(m_macros.at(index).key), used, m_macros.at(index).world);
}

void MacrosDialog::refreshProblem()
{
    m_problem->setText(m_current >= 0 ? problem(m_current) : QString());
    m_problem->setVisible(!m_problem->text().isEmpty());
}

bool MacrosDialog::checkAll()
{
    for (int i = 0; i < m_macros.size(); ++i) {
        const QString p = problem(i);
        if (!p.isEmpty()) {
            m_list->setCurrentRow(i);
            const QString name = m_macros.at(i).name.trimmed();
            QMessageBox::warning(this, tr("Macros"),
                                 tr("%1 can't be saved: %2")
                                     .arg(name.isEmpty() ? tr("(new macro)") : name, p));
            return false;
        }
    }
    return true;
}
