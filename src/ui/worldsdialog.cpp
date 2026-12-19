// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldsdialog.h"

#include "certificatedialog.h"
#include "core/passwordstore.h"
#include "tfstyle.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

WorldsDialog::WorldsDialog(const QList<WorldDef> &worlds, const TfStyle *style,
                           const QString &tfrcPath, QWidget *parent)
    : QDialog(parent), m_worlds(worlds), m_tfrcPath(tfrcPath)
{
    setWindowTitle(tr("Worlds"));

    auto *intro = new QLabel(tr(
        "The worlds tf can connect to (World › Connect). Worlds can be kept in your .tfrc, "
        "so terminal tf has them too. Worlds defined anywhere else (in other files tf loads, "
        "typed with /addworld, or in .tfrc lines QtFugue can't read) still work, but aren't "
        "listed here."));
    intro->setWordWrap(true);

    // ---- the list ----
    m_list = new QListWidget;
    m_list->setAccessibleName(tr("Worlds"));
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
    m_name = new QLineEdit;
    m_name->setObjectName(QStringLiteral("name"));
    m_type = new QComboBox;
    m_type->setObjectName(QStringLiteral("type"));
    m_type->setEditable(true);
    m_type->addItem(QString());
    m_type->addItems(Worlds::knownTypes());
    m_type->setToolTip(tr("How tf logs in, and which of its hooks and triggers apply "
                          "(tf's -T). tiny sends \"connect <character> <password>\"; lp, diku "
                          "and telnet send them on lines of their own."));
    m_host = new QLineEdit;
    m_host->setObjectName(QStringLiteral("host"));
    m_host->setPlaceholderText(tr("for example: example.org"));
    m_port = new QLineEdit;
    m_port->setObjectName(QStringLiteral("port"));
    m_character = new QLineEdit;
    m_character->setObjectName(QStringLiteral("character"));
    m_password = new QLineEdit;
    m_password->setObjectName(QStringLiteral("password"));
    m_password->setEchoMode(QLineEdit::Password);

    m_ssl = new QCheckBox(tr("&Secure connection (SSL/TLS)"));
    m_ssl->setObjectName(QStringLiteral("ssl"));
    m_ssl->setToolTip(tr("Connect with SSL/TLS (tf's -x). The server must offer it on this port."));
    m_verify = new QCheckBox(tr("&Verify the server's certificate"));
    m_verify->setObjectName(QStringLiteral("verify"));
    m_verify->setToolTip(tr("Connect only when the server's certificate is valid for its "
                            "host. Many MUDs use a certificate they made themselves: then "
                            "the connection is encrypted, but nothing confirms who is at the "
                            "other end."));
    m_checkCertificate = new QPushButton(tr("Chec&k Certificate..."));
    m_checkCertificate->setObjectName(QStringLiteral("checkCertificate"));
    m_checkCertificate->setToolTip(tr("Asks the server for its certificate now. If it isn't valid, "
                                      "you can choose to trust it."));
    m_certificate = new QLabel;
    m_certificate->setObjectName(QStringLiteral("certificate"));
    m_passwordManager = new QCheckBox(tr("Keep the character and password in %1")
                                          .arg(PasswordStore::name()));
    m_passwordManager->setObjectName(QStringLiteral("passwordManager"));
    m_passwordManager->setToolTip(tr("Otherwise they are kept with the world, as plain text."));
    m_passwordManager->setVisible(PasswordStore::available());
    m_inTfrc = new QCheckBox;
    m_inTfrc->setObjectName(QStringLiteral("inTfrc"));
    if (m_tfrcPath.isEmpty()) {
        m_inTfrc->setText(tr("Save in .tfrc"));
        m_inTfrc->setEnabled(false);
        m_inTfrc->setToolTip(tr("tf found no .tfrc at startup."));
    } else {
        m_inTfrc->setText(tr("Save in %1").arg(QFileInfo(m_tfrcPath).fileName()));
        m_inTfrc->setToolTip(tr("Keep the world as an /addworld line in %1, which terminal tf "
                                "reads too. Otherwise QtFugue keeps it in its own settings.")
                                 .arg(QDir::toNativeSeparators(m_tfrcPath)));
    }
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
    form->addRow(tr("&Host:"), m_host);
    form->addRow(tr("&Port:"), m_port);
    form->addRow(tr("&Character:"), m_character);
    form->addRow(tr("Pass&word:"), m_password);
    form->addRow(tr("&Type:"), m_type);
    form->addRow(QString(), m_ssl);
    form->addRow(QString(), m_verify);
    auto *certificateRow = new QHBoxLayout;
    certificateRow->addWidget(m_checkCertificate);
    certificateRow->addWidget(m_certificate, 1);
    form->addRow(QString(), certificateRow);
    form->addRow(QString(), m_passwordManager);
    form->addRow(QString(), m_inTfrc);
    form->addRow(QString(), m_problem);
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

    for (int i = 0; i < m_worlds.size(); ++i) {
        m_list->addItem(QString());
        refreshItem(i);
    }

    connect(m_add, &QPushButton::clicked, this, &WorldsDialog::addWorld);
    connect(m_checkCertificate, &QPushButton::clicked, this, &WorldsDialog::checkCertificate);
    connect(m_remove, &QPushButton::clicked, this, &WorldsDialog::removeWorld);
    connect(m_list, &QListWidget::currentRowChanged, this, &WorldsDialog::select);
    for (QLineEdit *e : {m_name, m_host, m_port, m_character, m_password})
        connect(e, &QLineEdit::textChanged, this, &WorldsDialog::editorChanged);
    connect(m_type, &QComboBox::editTextChanged, this, &WorldsDialog::editorChanged);
    for (QCheckBox *c : {m_ssl, m_verify, m_passwordManager, m_inTfrc})
        connect(c, &QCheckBox::toggled, this, &WorldsDialog::editorChanged);

    connect(m_buttons, &QDialogButtonBox::accepted, this, [this] {
        if (checkAll() && (!m_apply || m_apply(m_worlds)))
            accept();
    });
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] {
        if (checkAll() && m_apply)
            m_apply(m_worlds);
    });

    if (!m_worlds.isEmpty())
        m_list->setCurrentRow(0);
    else
        select(-1);
    resize(760, 460);
}

WorldsDialog::~WorldsDialog() = default;

void WorldsDialog::setWorlds(const QList<WorldDef> &worlds)
{
    const int row = m_current;
    m_current = -1;
    m_worlds = worlds;
    m_list->clear();
    for (int i = 0; i < m_worlds.size(); ++i) {
        m_list->addItem(QString());
        refreshItem(i);
    }
    if (m_worlds.isEmpty())
        select(-1);
    else
        m_list->setCurrentRow(qBound(0, row, int(m_worlds.size()) - 1));
}

void WorldsDialog::refreshItem(int row)
{
    QListWidgetItem *item = m_list->item(row);
    const WorldDef &w = m_worlds.at(row);
    QString text = w.name.isEmpty() ? tr("(new world)") : w.name;
    if (w.inTfrc)
        text += QStringLiteral("   ") + tr("(.tfrc)");
    item->setText(text);
    item->setToolTip(Worlds::problem(m_worlds, row));
}

void WorldsDialog::addWorld()
{
    WorldDef w;
    // a new world is checked, when it is made secure
    w.verifyCertificate = true;
    w.inPasswordManager = PasswordStore::available();
    w.inTfrc = !m_tfrcPath.isEmpty();
    m_worlds.append(w);
    m_list->addItem(QString());
    refreshItem(int(m_worlds.size()) - 1);
    m_list->setCurrentRow(int(m_worlds.size()) - 1);
    m_name->setFocus();
}

void WorldsDialog::removeWorld()
{
    const int row = m_current;
    if (row < 0)
        return;
    m_current = -1;	// don't write the editor back into the next world
    m_worlds.removeAt(row);
    delete m_list->takeItem(row);
    if (m_worlds.isEmpty())
        select(-1);
    else
        m_list->setCurrentRow(qMin(row, int(m_worlds.size()) - 1));
}

void WorldsDialog::select(int row)
{
    m_current = (row >= 0 && row < m_worlds.size()) ? row : -1;
    m_editor->setEnabled(m_current >= 0);
    m_remove->setEnabled(m_current >= 0);
    loadEditor();
}

void WorldsDialog::loadEditor()
{
    m_loading = true;
    const WorldDef w = m_current >= 0 ? m_worlds.at(m_current) : WorldDef();
    m_name->setText(w.name);
    m_type->setEditText(w.type);
    m_host->setText(w.host);
    m_port->setText(w.port);
    m_character->setText(w.character);
    m_password->setText(w.password);
    m_ssl->setChecked(w.ssl);
    m_verify->setChecked(w.verifyCertificate);
    m_verify->setEnabled(w.ssl);
    m_passwordManager->setChecked(w.inPasswordManager);
    m_inTfrc->setChecked(w.inTfrc);
    m_loading = false;
    m_certificateValid = false;
    refreshProblem();
}

void WorldsDialog::editorChanged()
{
    if (m_loading || m_current < 0)
        return;
    WorldDef &w = m_worlds[m_current];
    w.name = m_name->text().trimmed();
    w.type = m_type->currentText().trimmed();
    const QString host = m_host->text().trimmed(), port = m_port->text().trimmed();
    if (host != w.host || port != w.port) {
        w.trustedCertificate.clear();	// it was another server's
        m_certificateValid = false;
    }
    w.host = host;
    w.port = port;
    w.character = m_character->text();
    w.password = m_password->text();
    w.ssl = m_ssl->isChecked();
    w.verifyCertificate = m_verify->isChecked();
    w.inPasswordManager = m_passwordManager->isChecked();
    w.inTfrc = m_inTfrc->isChecked();
    m_verify->setEnabled(w.ssl);
    refreshItem(m_current);
    refreshProblem();
}

void WorldsDialog::refreshProblem()
{
    m_problem->setText(m_current >= 0 ? Worlds::problem(m_worlds, m_current) : QString());
    m_problem->setVisible(!m_problem->text().isEmpty());
    const WorldDef w = m_current >= 0 ? m_worlds.at(m_current) : WorldDef();
    m_checkCertificate->setEnabled(w.ssl && !w.host.isEmpty() && !w.port.isEmpty()
                                   && m_problem->text().isEmpty());
    m_certificate->setText(!w.ssl || !w.verifyCertificate      ? QString()
                           : !w.trustedCertificate.isEmpty() ? tr("You trust this server's own")
                           : m_certificateValid              ? tr("It is valid")
                                                             : QString());
}

void WorldsDialog::checkCertificate()
{
    const WorldDef w = m_worlds.at(m_current);
    QString fingerprint;
    const CertificateDialog::Answer answer = CertificateDialog::check(this, w.host, w.port, &fingerprint);
    if (answer != CertificateDialog::Valid && answer != CertificateDialog::Trusted)
        return;
    m_worlds[m_current].trustedCertificate = fingerprint;
    m_certificateValid = answer == CertificateDialog::Valid;
    m_verify->setChecked(true);	// what was checked is worth checking again
    refreshProblem();
}

bool WorldsDialog::checkAll()
{
    for (int i = 0; i < m_worlds.size(); ++i) {
        const QString p = Worlds::problem(m_worlds, i);
        if (!p.isEmpty()) {
            m_list->setCurrentRow(i);
            const QString name = m_worlds.at(i).name.isEmpty() ? tr("(new world)") : m_worlds.at(i).name;
            QMessageBox::warning(this, tr("Worlds"), tr("%1 can't be saved: %2").arg(name, p));
            return false;
        }
    }
    return true;
}
