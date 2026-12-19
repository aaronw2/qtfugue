// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

class QWidget;

// Checks a server's certificate while the user waits, and asks what to do
// when it isn't valid.
namespace CertificateDialog {

enum Answer {
    Valid,	// nothing to ask
    Trusted,	// the user trusts this one: fingerprint is its
    Unchecked,	// it couldn't be checked, and the user goes on without
    Cancelled
};

Answer check(QWidget *parent, const QString &host, const QString &port, QString *fingerprint);

} // namespace CertificateDialog
