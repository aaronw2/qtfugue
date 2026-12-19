# Licence

QtFugue is copyright 2026 Aaron Williams. It contains TinyFugue, copyright
1993-2007 Ken Keys (see below).

QtFugue is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version. The full text is in [COPYING](COPYING).

## TinyFugue

The engine (`engine/`) and the macro library (`tf-lib/`) are TinyFugue 5.0
beta 8, copyright 1993-2007 Ken Keys, with changes for QtFugue. Its files say
they are "protected under the terms of the GNU General Public License" without
naming a version; section 9 of the GPL version 2 that TinyFugue shipped
([COPYING.tf](COPYING.tf)) lets such a program be used under any version, so
the combined program is distributed under version 3 or later. Ken Keys's
copyright notices are kept in every file.

## Libraries

- Qt 6 (LGPL-3.0 or GPL), used through dynamic linking.
- PCRE2 (BSD-3-Clause with the PCRE2 exception), as part of Qt: tf's regular
  expressions are Qt's QRegularExpression.
- zlib (zlib licence), if found at build time, for MCCP compression.
- QtKeychain (BSD-3-Clause), if found at build time, for logins in the
  system's password manager.
- Hunspell (MPL-1.1, GPL-2.0 or LGPL-2.1, at the user's choice), if found at
  build time, for spell checking. Dictionaries are not part of QtFugue; each
  carries its own licence.
