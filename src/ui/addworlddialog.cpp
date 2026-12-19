// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "addworlddialog.h"

#include "certificatedialog.h"
#include "core/passwordstore.h"
#include "tfstyle.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

AddWorldDialog::AddWorldDialog(const QList<WorldDef> &existing, const TfStyle *style, QWidget *parent)
    : QDialog(parent), m_existing(existing)
{
    setWindowTitle(tr("Add World"));
    auto edit = [](const char *name) {
        auto *e = new QLineEdit;
        e->setObjectName(QLatin1String(name));
        return e;
    };
    auto check = [](const QString &text, const char *name) {
        auto *c = new QCheckBox(text);
        c->setObjectName(QLatin1String(name));
        return c;
    };
    m_name = edit("name");
    m_name->setToolTip(tr("What its tab and the Connect menu call it. No spaces."));
    m_host = edit("host");
    m_host->setPlaceholderText(tr("for example: example.org"));
    m_port = edit("port");
    m_port->setPlaceholderText(tr("for example: 4201"));
    m_ssl = check(tr("&Secure connection (SSL/TLS)"), "ssl");
    m_ssl->setToolTip(tr("The server must offer it on this port."));
    m_verify = check(tr("&Verify the server's certificate"), "verify");
    m_verify->setToolTip(tr("Checks it when you click Add World, and each time you connect. If the "
                            "server made the certificate itself, you are asked whether to trust it."));
    m_verify->setChecked(true);
    m_character = edit("character");
    m_character->setToolTip(tr("Leave it and the password empty to log in yourself."));
    m_password = edit("password");
    m_password->setEchoMode(QLineEdit::Password);
    m_passwordManager = check(tr("Keep the character and password in %1").arg(PasswordStore::name()),
                              "passwordManager");
    m_passwordManager->setToolTip(tr("Otherwise they are kept with the world, as plain text."));
    m_passwordManager->setVisible(PasswordStore::available());
    m_passwordManager->setChecked(PasswordStore::available());
    m_problem = new QLabel;
    m_problem->setObjectName(QStringLiteral("problem"));
    m_problem->setWordWrap(true);
    QPalette pal = m_problem->palette();
    pal.setColor(QPalette::WindowText, style->warning());
    m_problem->setPalette(pal);

    auto *form = new QFormLayout;
    form->addRow(tr("&Name:"), m_name);
    form->addRow(tr("&Host:"), m_host);
    form->addRow(tr("&Port:"), m_port);
    form->addRow(QString(), m_ssl);
    form->addRow(QString(), m_verify);
    form->addRow(tr("&Character:"), m_character);
    form->addRow(tr("Pass&word:"), m_password);
    form->addRow(QString(), m_passwordManager);
    form->addRow(QString(), m_problem);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_add = buttons->addButton(tr("&Add World"), QDialogButtonBox::AcceptRole);
    m_add->setObjectName(QStringLiteral("add"));
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(buttons);
    m_add->setDefault(true);	// now that it is in the dialog

    for (QLineEdit *e : {m_name, m_host, m_port})
        connect(e, &QLineEdit::textChanged, this, &AddWorldDialog::changed);
    connect(m_ssl, &QCheckBox::toggled, this, &AddWorldDialog::changed);
    connect(buttons, &QDialogButtonBox::accepted, this, &AddWorldDialog::add);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    changed();
    resize(460, sizeHint().height());
}

WorldDef AddWorldDialog::world() const
{
    WorldDef w;
    w.name = m_name->text().trimmed();
    w.host = m_host->text().trimmed();
    w.port = m_port->text().trimmed();
    w.ssl = m_ssl->isChecked();
    w.verifyCertificate = m_verify->isChecked();
    w.character = m_character->text();
    w.password = m_password->text();
    w.inPasswordManager = m_passwordManager->isChecked();
    return w;
}

void AddWorldDialog::changed()
{
    const WorldDef w = world();
    const bool complete = !w.name.isEmpty() && !w.host.isEmpty() && !w.port.isEmpty();
    // say what is wrong, not what is still to be filled in
    const QString problem = w.name.isEmpty() || (!w.isDefault() && !complete)
                                ? QString()
                                : Worlds::problem(m_existing + QList<WorldDef>{w}, int(m_existing.size()));
    m_problem->setText(problem);
    m_verify->setEnabled(w.ssl);
    m_add->setEnabled(complete && problem.isEmpty());
}

void AddWorldDialog::add()
{
    WorldDef w = world();
    if (w.ssl && w.verifyCertificate
        && CertificateDialog::check(this, w.host, w.port, &w.trustedCertificate) == CertificateDialog::Cancelled)
        return;
    if (!m_apply || m_apply(w))
        accept();
}
