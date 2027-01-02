// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

// The 8-bit encodings Hunspell dictionaries may be in.  Qt itself converts
// only to Latin-1 and Unicode unless it was built with ICU.
namespace DictionaryEncoding {

// The characters of the bytes from 0x80 up, 128 of them, for an encoding as
// a dictionary names it (ISO8859-2, KOI8-R, microsoft-cp1251); null for
// UTF-8 and any that isn't known.
const char16_t *table(const QByteArray &name);

// With a null table, UTF-8.  What the encoding hasn't got becomes "?".
QByteArray encode(const QString &text, const char16_t *table);
QString decode(const QByteArray &bytes, const char16_t *table);

} // namespace DictionaryEncoding
