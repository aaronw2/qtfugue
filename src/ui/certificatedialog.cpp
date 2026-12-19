// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "certificatedialog.h"

#include "core/certificatecheck.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QLocale>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>

static QString tr(const char *text)
{
    return QCoreApplication::translate("CertificateDialog", text);
}

// What a certificate says is the server's word: shown as plain text, and
// only so much of it.
static QString shown(const QStringList &parts)
{
    QString text = parts.join(QStringLiteral(", ")).simplified();
    text.removeIf([](QChar c) { return !c.isPrint(); });
    if (text.size() > 100)
        text = text.left(99) + QChar(0x2026);
    return text.isEmpty() ? tr("(not given)") : text.toHtmlEscaped();
}

static QString describe(const QSslCertificate &c)
{
    auto name = [](const QStringList &common, const QStringList &organization) {
        return shown(common.isEmpty() ? organization : common);
    };
    QString digits = CertificateCheck::fingerprint(c).toUpper();
    for (qsizetype i = digits.size() - 2; i > 0; i -= 2)
        digits.insert(i, i == 32 ? QStringLiteral("<br>") : QStringLiteral(":"));
    const QLocale locale;
    auto row = [](const QString &label, const QString &value) {
        return QStringLiteral("<tr><td>%1&nbsp;</td><td>%2</td></tr>").arg(label, value);
    };
    return QStringLiteral("<table>")
           + row(tr("Issued to:"), name(c.subjectInfo(QSslCertificate::CommonName),
                                        c.subjectInfo(QSslCertificate::Organization)))
           + row(tr("Issued by:"), c.isSelfSigned()
                                       ? tr("itself (self-signed)")
                                       : name(c.issuerInfo(QSslCertificate::CommonName),
                                              c.issuerInfo(QSslCertificate::Organization)))
           + row(tr("Valid:"), tr("%1 to %2").arg(locale.toString(c.effectiveDate().date(), QLocale::ShortFormat),
                                                  locale.toString(c.expiryDate().date(), QLocale::ShortFormat)))
           + row(tr("SHA-256:"), digits) + QStringLiteral("</table>");
}

CertificateDialog::Answer CertificateDialog::check(QWidget *parent, const QString &host,
                                                   const QString &port, QString *fingerprint)
{
    fingerprint->clear();
    CertificateCheck check;
    {
        QProgressDialog progress(tr("Checking the certificate of %1...").arg(host), tr("Cancel"), 0, 0, parent);
        progress.setWindowTitle(tr("Certificate"));
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(400);
        QEventLoop loop;
        QObject::connect(&check, &CertificateCheck::finished, &loop, &QEventLoop::quit);
        QObject::connect(&progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
        check.start(host, port == QLatin1String("telnet") ? 23 : port.toUShort());
        progress.setValue(0);
        loop.exec();
        if (progress.wasCanceled())
            return Cancelled;
    }
    if (check.status() == CertificateCheck::Valid)
        return Valid;

    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("Certificate"));
    box.setTextFormat(Qt::RichText);	// with all that isn't ours escaped
    QPushButton *go;
    if (check.status() == CertificateCheck::Failed) {
        box.setObjectName(QStringLiteral("certificateFailed"));
        box.setText(tr("%1 port %2 didn't make a secure connection.").arg(host, port).toHtmlEscaped());
        box.setInformativeText(QStringLiteral("<p>%1</p><p>%2</p>").arg(
            check.errorString().toHtmlEscaped(),
            tr("The server may be down, or may not offer SSL on this port. You can go on without "
               "checking: the certificate must then be valid when you connect.").toHtmlEscaped()));
        go = box.addButton(tr("&Go On Without Checking"), QMessageBox::AcceptRole);
    } else {
        const QSslCertificate c = check.certificate();
        QStringList why;
        for (const QSslError &e : check.errors())
            if (!why.contains(e.errorString()))
                why << e.errorString();
        box.setObjectName(QStringLiteral("certificateNotTrusted"));
        box.setText((c.isSelfSigned() ? tr("%1 made its certificate itself.")
                                      : tr("The certificate of %1 isn't valid.")).arg(host).toHtmlEscaped());
        box.setInformativeText(QStringLiteral("<p>%1</p>%2<p>%3</p>").arg(
            why.join(QStringLiteral(". ")).toHtmlEscaped() + QLatin1Char('.'), describe(c),
            tr("Many MUDs use such a certificate, but nothing confirms that this is the real server. "
               "If you trust it, QtFugue remembers this certificate, and won't connect if the server "
               "ever shows another.").toHtmlEscaped()));
        go = box.addButton(tr("&Trust This Certificate"), QMessageBox::AcceptRole);
    }
    go->setObjectName(QStringLiteral("goOn"));
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    if (box.clickedButton() != go)
        return Cancelled;
    if (check.status() == CertificateCheck::Failed)
        return Unchecked;
    *fingerprint = CertificateCheck::fingerprint(check.certificate());
    return Trusted;
}
