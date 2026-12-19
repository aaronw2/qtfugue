// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QSslCertificate>
#include <QSslError>

class QSslSocket;

// Asks a server for its SSL certificate, and whether it is valid for the
// host: connects, and hangs up without sending anything.
class CertificateCheck : public QObject {
    Q_OBJECT
public:
    enum Status {
        Valid,	// the system trusts it, and it is the host's
        NotTrusted,	// errors() says why
        Failed	// no secure connection: errorString() says why
    };

    explicit CertificateCheck(QObject *parent = nullptr);

    void start(const QString &host, quint16 port, int timeoutMs = 15000);

    Status status() const { return m_status; }
    QList<QSslError> errors() const { return m_errors; }
    QString errorString() const { return m_errorString; }
    QSslCertificate certificate() const { return m_certificate; }

    // SHA-256, as lower-case hex: what tells one certificate from another
    static QString fingerprint(const QSslCertificate &certificate);

signals:
    void finished();	// once

private:
    void finish(Status status);

    QSslSocket *m_socket = nullptr;
    bool m_done = false;
    Status m_status = Failed;
    QList<QSslError> m_errors;
    QString m_errorString;
    QSslCertificate m_certificate;
};
