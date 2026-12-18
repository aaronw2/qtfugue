// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Worlds' characters and passwords in the system's password manager (the
// Secret Service on Linux, the Keychain on macOS, the Credential Manager on
// Windows), through QtKeychain.  Built without QtKeychain, there is none.
//
// Each call waits for the password manager, which may first ask the user to
// unlock it.
namespace PasswordStore {

struct Credentials {
    QString character, password;
};

bool available();	// built with QtKeychain
QString name();	// what this system calls it, for messages

// false, with error empty, when it holds nothing for the world
bool read(const QString &world, Credentials *out, QString *error);
bool write(const QString &world, const Credentials &credentials, QString *error);
// true when it held nothing for the world, too
bool remove(const QString &world, QString *error);

} // namespace PasswordStore
