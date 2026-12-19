// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "certificatecheck.h"

#include <QCryptographicHash>
#include <QSslSocket>
#include <QTimer>

CertificateCheck::CertificateCheck(QObject *parent) : QObject(parent) {}

QString CertificateCheck::fingerprint(const QSslCertificate &certificate)
{
    if (certificate.isNull())
        return QString();
    return QString::fromLatin1(certificate.digest(QCryptographicHash::Sha256).toHex());
}

void CertificateCheck::start(const QString &host, quint16 port, int timeoutMs)
{
    if (!QSslSocket::supportsSsl()) {
        m_errorString = tr("SSL is not available in this Qt installation");
        QTimer::singleShot(0, this, [this] { finish(Failed); });
        return;
    }
    m_socket = new QSslSocket(this);
    connect(m_socket, &QSslSocket::sslErrors, this, [this](const QList<QSslError> &errors) {
        m_errors = errors;	// not ignored: the connection ends here
        m_certificate = m_socket->peerCertificate();
        finish(m_certificate.isNull() ? Failed : NotTrusted);
    });
    connect(m_socket, &QSslSocket::encrypted, this, [this] {
        m_certificate = m_socket->peerCertificate();
        finish(Valid);
    });
    connect(m_socket, &QAbstractSocket::errorOccurred, this, [this] {
        m_errorString = m_socket->errorString();
        finish(Failed);
    });
    QTimer::singleShot(timeoutMs, this, [this] {
        m_errorString = tr("the server didn't answer in time");
        finish(Failed);
    });
    m_socket->connectToHostEncrypted(host, port);
}

void CertificateCheck::finish(Status status)
{
    if (m_done)
        return;
    m_done = true;
    m_status = status;
    if (status == Failed && m_errorString.isEmpty())
        m_errorString = tr("the server sent no certificate");
    if (m_socket) {
        m_socket->disconnect(this);
        // not from inside the socket's own signal
        QTimer::singleShot(0, m_socket, [s = m_socket] { s->abort(); });
    }
    emit finished();
}
