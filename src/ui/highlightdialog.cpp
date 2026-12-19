// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "highlightdialog.h"

#include "colorbutton.h"
#include "tfstyle.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSpinBox>
#include <QSyntaxHighlighter>
#include <QVBoxLayout>

// Shows the selected rule on the sample text as the output view would.
class RulePreview : public QSyntaxHighlighter {
public:
    RulePreview(QTextDocument *doc, const TfStyle *style) : QSyntaxHighlighter(doc), m_style(style) {}

    void setRule(const HighlightRule &rule)
    {
        m_rule = rule;
        m_re = Highlights::tfRegex(rule.effectivePattern());
        m_ok = !rule.pattern.isEmpty() && m_re.isValid() && rule.part <= m_re.captureCount();
        rehighlight();
    }

    bool matches(const QString &line) const { return m_ok && m_re.match(line).hasMatch(); }

protected:
    void highlightBlock(const QString &text) override
    {
        if (!m_ok)
            return;
        const QTextCharFormat f = m_style->format(m_rule.attrBits());
        if (m_rule.part == HighlightRule::WholeLine) {
            if (m_re.match(text).hasMatch())
                setFormat(0, int(text.size()), f);
            return;
        }
        auto it = m_re.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            if (m.capturedStart(m_rule.part) >= 0)
                setFormat(int(m.capturedStart(m_rule.part)), int(m.capturedLength(m_rule.part)), f);
        }
    }

private:
    const TfStyle *m_style;
    HighlightRule m_rule;
    QRegularExpression m_re;
    bool m_ok = false;
};

static void sortByPriority(QList<HighlightRule> *rules)
{
    std::stable_sort(rules->begin(), rules->end(),
                     [](const HighlightRule &a, const HighlightRule &b) { return a.priority > b.priority; });
}

HighlightDialog::HighlightDialog(const QList<HighlightRule> &rules, const QStringList &worlds,
                                 const TfStyle *style, const QString &tfrcPath, QWidget *parent)
    : QDialog(parent), m_rules(rules), m_style(style), m_tfrcPath(tfrcPath)
{
    setWindowTitle(tr("Highlights"));
    sortByPriority(&m_rules);

    auto *intro = new QLabel(tr(
        "Text from a world that matches a rule's regular expression is shown in the rule's "
        "colours; where rules overlap, the higher priority wins. Rules can be kept in your "
        ".tfrc, so terminal tf uses them too. The expressions are Perl-compatible, as in "
        "tf's /def -mregexp, and ignore case unless they have a capital letter."));
    intro->setWordWrap(true);

    // ---- the list ----
    m_list = new QListWidget;
    m_list->setAccessibleName(tr("Rules"));
    m_add = new QPushButton(tr("&Add"));
    m_add->setObjectName(QStringLiteral("add"));
    m_remove = new QPushButton(tr("&Remove"));
    auto *listButtons = new QHBoxLayout;
    listButtons->addWidget(m_add);
    listButtons->addWidget(m_remove);
    listButtons->addStretch(1);
    auto *listSide = new QVBoxLayout;
    listSide->addWidget(m_list, 1);
    listSide->addLayout(listButtons);

    // ---- the editor ----
    m_pattern = new QLineEdit;
    m_pattern->setObjectName(QStringLiteral("pattern"));
    m_pattern->setFont(style->font());
    m_pattern->setPlaceholderText(tr("for example: ^(\\S+) pages, "));
    m_ignoreCase = new QCheckBox(tr("&Ignore case"));
    m_priority = new QSpinBox;
    m_priority->setObjectName(QStringLiteral("priority"));
    m_priority->setRange(0, 1000000);
    m_priority->setToolTip(tr("Where rules overlap, the higher priority wins (tf's -p)."));
    m_inTfrc = new QCheckBox;
    m_inTfrc->setObjectName(QStringLiteral("inTfrc"));
    if (m_tfrcPath.isEmpty()) {
        m_inTfrc->setText(tr("Save in .tfrc"));
        m_inTfrc->setEnabled(false);
        m_inTfrc->setToolTip(tr("tf found no .tfrc at startup."));
    } else {
        m_inTfrc->setText(tr("Save in %1").arg(QFileInfo(m_tfrcPath).fileName()));
        m_inTfrc->setToolTip(tr("Keep the rule as a /def line in %1, which terminal tf reads too. "
                                "Otherwise QtFugue keeps it in its own settings.")
                                 .arg(QDir::toNativeSeparators(m_tfrcPath)));
    }
    m_part = new QComboBox;
    m_part->setObjectName(QStringLiteral("part"));
    m_part->addItem(tr("Matched text"), int(HighlightRule::Match));
    m_part->addItem(tr("Whole line"), int(HighlightRule::WholeLine));
    for (int g = 1; g <= 9; ++g)
        m_part->addItem(tr("Group %1").arg(g), g);
    m_fg = new ColorButton(style, tr("Unchanged"));
    m_bg = new ColorButton(style, tr("None"));
    m_bold = new QCheckBox(tr("&Bold"));
    m_bold->setObjectName(QStringLiteral("bold"));
    m_underline = new QCheckBox(tr("U&nderline"));
    m_world = new QComboBox;
    m_world->setEditable(true);
    m_world->addItem(tr("All worlds"), QString());
    for (const QString &w : worlds)
        if (w.compare(QLatin1String("default"), Qt::CaseInsensitive) != 0)
            m_world->addItem(w, w);
    m_sound = new QComboBox;
    m_sound->setObjectName(QStringLiteral("sound"));
    m_sound->addItem(tr("None"), QString());
    m_soundVolume = new QSpinBox;
    m_soundVolume->setObjectName(QStringLiteral("soundVolume"));
    m_soundVolume->setAccessibleName(tr("Volume"));
    m_soundVolume->setRange(1, 100);
    m_soundVolume->setSingleStep(10);
    m_soundVolume->setPrefix(tr("Volume "));
    m_soundVolume->setSuffix(tr("%"));
    m_soundVolume->setToolTip(tr("How loud this sound is. The volume of all sounds is in Options > Sounds."));
    m_playSound = new QPushButton(tr("P&lay"));
    m_playSound->setObjectName(QStringLiteral("playSound"));
    m_playSound->setEnabled(false);
    auto *soundRow = new QHBoxLayout;
    soundRow->addWidget(m_sound, 1);
    soundRow->addWidget(m_soundVolume);
    soundRow->addWidget(m_playSound);
    m_problem = new QLabel;
    m_problem->setObjectName(QStringLiteral("problem"));
    m_problem->setWordWrap(true);
    {
        QPalette pal = m_problem->palette();
        pal.setColor(QPalette::WindowText, style->warning());
        m_problem->setPalette(pal);
    }

    m_sample = new QPlainTextEdit;
    m_sample->setObjectName(QStringLiteral("sample"));
    m_sample->setFont(style->font());
    m_sample->setAccessibleName(tr("Sample text"));
    m_sample->setPlaceholderText(tr("Type or paste lines from a world to try the rule on."));
    m_sample->setLineWrapMode(QPlainTextEdit::NoWrap);
    {
        QPalette pal = m_sample->palette();
        pal.setColor(QPalette::Base, style->background());
        pal.setColor(QPalette::Text, style->foreground());
        m_sample->setPalette(pal);
    }
    m_preview = new RulePreview(m_sample->document(), style);
    m_matches = new QLabel;
    m_matches->setObjectName(QStringLiteral("matches"));

    auto *style2 = new QHBoxLayout;
    style2->addWidget(m_bold);
    style2->addWidget(m_underline);
    style2->addStretch(1);

    auto *form = new QFormLayout;
    form->addRow(tr("&Pattern:"), m_pattern);
    form->addRow(QString(), m_ignoreCase);
    form->addRow(tr("&Highlight:"), m_part);
    form->addRow(tr("&Colour:"), m_fg);
    form->addRow(tr("Bac&kground:"), m_bg);
    form->addRow(QString(), style2);
    auto *soundLabel = new QLabel(tr("&Sound:"));
    soundLabel->setBuddy(m_sound);	// its key goes to the list
    form->addRow(soundLabel, soundRow);
    form->addRow(tr("&World:"), m_world);
    form->addRow(tr("P&riority:"), m_priority);
    form->addRow(QString(), m_inTfrc);
    form->addRow(QString(), m_problem);
    form->addRow(tr("&Try it:"), m_sample);
    form->addRow(QString(), m_matches);
    m_editor = new QWidget;
    m_editor->setLayout(form);
    form->setContentsMargins(0, 0, 0, 0);

    auto *columns = new QHBoxLayout;
    columns->addLayout(listSide, 2);
    columns->addWidget(m_editor, 3);

    m_buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel
                                     | QDialogButtonBox::Apply);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(intro);
    layout->addLayout(columns, 1);
    layout->addWidget(m_buttons);

    for (int i = 0; i < m_rules.size(); ++i) {
        m_list->addItem(QString());
        refreshItem(i);
    }

    connect(m_add, &QPushButton::clicked, this, &HighlightDialog::addRule);
    connect(m_remove, &QPushButton::clicked, this, &HighlightDialog::removeRule);
    connect(m_list, &QListWidget::currentRowChanged, this, &HighlightDialog::select);
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        const int row = m_list->row(item);
        if (m_loading || row < 0 || row >= m_rules.size())
            return;
        m_rules[row].enabled = item->checkState() == Qt::Checked;
    });
    connect(m_pattern, &QLineEdit::textChanged, this, &HighlightDialog::editorChanged);
    connect(m_ignoreCase, &QCheckBox::toggled, this, &HighlightDialog::editorChanged);
    connect(m_part, &QComboBox::currentIndexChanged, this, &HighlightDialog::editorChanged);
    connect(m_fg, &ColorButton::colorChanged, this, &HighlightDialog::editorChanged);
    connect(m_bg, &ColorButton::colorChanged, this, &HighlightDialog::editorChanged);
    connect(m_bold, &QCheckBox::toggled, this, &HighlightDialog::editorChanged);
    connect(m_underline, &QCheckBox::toggled, this, &HighlightDialog::editorChanged);
    connect(m_sound, &QComboBox::currentIndexChanged, this, &HighlightDialog::editorChanged);
    connect(m_soundVolume, &QSpinBox::valueChanged, this, &HighlightDialog::editorChanged);
    connect(m_playSound, &QPushButton::clicked, this, [this] {
        if (m_play)
            m_play(m_sound->currentData().toString(), m_soundVolume->value());
    });
    connect(m_world, &QComboBox::editTextChanged, this, &HighlightDialog::editorChanged);
    connect(m_priority, &QSpinBox::valueChanged, this, &HighlightDialog::editorChanged);
    connect(m_inTfrc, &QCheckBox::toggled, this, &HighlightDialog::editorChanged);
    connect(m_sample, &QPlainTextEdit::textChanged, this, &HighlightDialog::countMatches);

    connect(m_buttons, &QDialogButtonBox::accepted, this, [this] {
        if (checkAll() && (!m_apply || m_apply(m_rules)))
            accept();
    });
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] {
        if (checkAll() && m_apply)
            m_apply(m_rules);
    });

    if (!m_rules.isEmpty())
        m_list->setCurrentRow(0);
    else
        select(-1);
    resize(860, 560);
}

HighlightDialog::~HighlightDialog() = default;

void HighlightDialog::setRules(const QList<HighlightRule> &rules)
{
    const int row = m_current;
    m_current = -1;
    m_rules = rules;
    sortByPriority(&m_rules);
    m_list->clear();
    for (int i = 0; i < m_rules.size(); ++i) {
        m_list->addItem(QString());
        refreshItem(i);
    }
    if (m_rules.isEmpty())
        select(-1);
    else
        m_list->setCurrentRow(qBound(0, row, int(m_rules.size()) - 1));
}

void HighlightDialog::setSounds(const QStringList &sounds, const QString &note,
                                std::function<void(const QString &, int)> play)
{
    m_loading = true;
    for (const QString &s : sounds)
        m_sound->addItem(s, s);
    m_sound->setToolTip(note);
    m_play = std::move(play);
    m_loading = false;
    loadEditor();
}

void HighlightDialog::refreshItem(int row)
{
    QListWidgetItem *item = m_list->item(row);
    const HighlightRule &r = m_rules.at(row);
    m_loading = true;
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(r.enabled ? Qt::Checked : Qt::Unchecked);
    QString text = r.pattern.isEmpty() ? tr("(new rule)") : r.pattern;
    if (r.inTfrc)
        text += QStringLiteral("   ") + tr("(.tfrc)");
    item->setText(text);
    item->setFont(m_style->font());
    const QTextCharFormat f = m_style->format(r.attrBits());
    item->setForeground(f.foreground());
    item->setBackground(f.background().style() != Qt::NoBrush ? f.background()
                                                              : QBrush(m_style->background()));
    item->setToolTip(r.problem().isEmpty() ? QString() : r.problem());
    m_loading = false;
}

void HighlightDialog::addRule()
{
    HighlightRule r;
    r.foreground = 11;	// brightyellow
    r.inTfrc = !m_tfrcPath.isEmpty();
    m_rules.append(r);
    m_list->addItem(QString());
    refreshItem(int(m_rules.size()) - 1);
    m_list->setCurrentRow(int(m_rules.size()) - 1);
    m_pattern->setFocus();
}

void HighlightDialog::removeRule()
{
    const int row = m_current;
    if (row < 0)
        return;
    m_current = -1;	// don't write the editor back into the next rule
    m_rules.removeAt(row);
    delete m_list->takeItem(row);
    if (m_rules.isEmpty())
        select(-1);
    else
        m_list->setCurrentRow(qMin(row, int(m_rules.size()) - 1));
}

void HighlightDialog::select(int row)
{
    m_current = (row >= 0 && row < m_rules.size()) ? row : -1;
    m_editor->setEnabled(m_current >= 0);
    m_remove->setEnabled(m_current >= 0);
    loadEditor();
}

void HighlightDialog::loadEditor()
{
    m_loading = true;
    const HighlightRule r = m_current >= 0 ? m_rules.at(m_current) : HighlightRule();
    m_pattern->setText(r.pattern);
    m_ignoreCase->setChecked(r.caseInsensitive);
    m_part->setCurrentIndex(qMax(0, m_part->findData(r.part)));
    m_fg->setColor(r.foreground);
    m_bg->setColor(r.background);
    m_bold->setChecked(r.bold);
    m_underline->setChecked(r.underline);
    int sound = m_sound->findData(r.sound);
    if (sound < 0) {	// not in the folder (any more): keep it
        m_sound->addItem(r.sound, r.sound);
        sound = m_sound->count() - 1;
    }
    m_sound->setCurrentIndex(sound);
    m_soundVolume->setValue(r.soundVolume);
    m_soundVolume->setEnabled(!r.sound.isEmpty());
    m_playSound->setEnabled(m_play && !r.sound.isEmpty());
    m_priority->setValue(r.priority);
    m_inTfrc->setChecked(r.inTfrc);
    const int w = r.world.isEmpty() ? 0 : m_world->findData(r.world, Qt::UserRole, Qt::MatchFixedString);
    if (w >= 0)
        m_world->setCurrentIndex(w);
    else
        m_world->setEditText(r.world);
    m_loading = false;
    refreshPreview();
}

void HighlightDialog::editorChanged()
{
    if (m_loading || m_current < 0)
        return;
    HighlightRule &r = m_rules[m_current];
    r.pattern = m_pattern->text();
    r.caseInsensitive = m_ignoreCase->isChecked();
    r.part = m_part->currentData().toInt();
    r.foreground = m_fg->color();
    r.background = m_bg->color();
    r.bold = m_bold->isChecked();
    r.underline = m_underline->isChecked();
    r.sound = m_sound->currentData().toString();
    r.soundVolume = m_soundVolume->value();
    m_soundVolume->setEnabled(!r.sound.isEmpty());
    m_playSound->setEnabled(m_play && !r.sound.isEmpty());
    r.priority = m_priority->value();
    r.inTfrc = m_inTfrc->isChecked();
    const QString w = m_world->currentText().trimmed();
    r.world = (w.isEmpty() || w == m_world->itemText(0)) ? QString() : w;
    refreshItem(m_current);
    refreshPreview();
}

void HighlightDialog::refreshPreview()
{
    const HighlightRule r = m_current >= 0 ? m_rules.at(m_current) : HighlightRule();
    m_problem->setText(m_current >= 0 ? r.problem() : QString());
    m_problem->setVisible(!m_problem->text().isEmpty());
    // recolouring the sample counts as a text change: don't recount for it
    m_recolouring = true;
    m_preview->setRule(r);
    m_recolouring = false;
    countMatches();
}

void HighlightDialog::countMatches()
{
    if (m_recolouring)
        return;
    const QStringList lines = m_sample->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    int n = 0;
    for (const QString &l : lines)
        n += m_preview->matches(l);
    if (lines.isEmpty())
        m_matches->clear();
    else if (lines.size() == 1)
        m_matches->setText(n ? tr("Matches the line.") : tr("Doesn't match the line."));
    else
        m_matches->setText(tr("Matches %1 of %2 lines.").arg(n).arg(lines.size()));
}

bool HighlightDialog::checkAll()
{
    for (int i = 0; i < m_rules.size(); ++i) {
        const HighlightRule &r = m_rules.at(i);
        if (!r.enabled)
            continue;
        const QString p = r.problem();
        if (!p.isEmpty()) {
            m_list->setCurrentRow(i);
            QMessageBox::warning(this, tr("Highlights"),
                                 tr("Rule %1 can't be used: %2").arg(i + 1).arg(p));
            return false;
        }
    }
    return true;
}
