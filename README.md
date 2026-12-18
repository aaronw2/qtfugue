# QtFugue

TinyFugue's engine with a Qt user interface.

[TinyFugue](https://tinyfugue.sourceforge.net/) (tf) is a long-standing,
scriptable client for MUDs and MUCKs. QtFugue keeps tf's engine unchanged in
what it does (worlds, triggers, macros, `/commands` and your `.tfrc`) and
puts it in a desktop window for Linux, Windows and macOS.

- **A tab per world**, plus tf's own tab. Tab titles show when a world is
  connecting or disconnected, and when it has new text.
- **An input box several lines high**, with tf's history keys (Up/Down,
  Ctrl+P/N, Alt+P/N). The lines you send are kept between runs.
- **Send as** Command, Say, Whisper, Page or Spoof (Ctrl+1 to Ctrl+5), with
  formats you can change to fit your server, and a counter that warns
  before a line passes the server's limit.
- **Highlights**: colour matching lines or parts of lines. QtFugue edits
  the highlight `/def`s in your `.tfrc` too.
- **Command buttons** that send commands with one click.
- **Saved, searchable output**: the last 20,000 lines of each world are
  kept, and Ctrl+F searches them.
- **Links**: web addresses in the output open in your browser.
- **Spell checking** in the input box with Hunspell, with a choice of
  dictionary.
- **Macros**: commands sent one at a time, a pause apart, that stop when
  a word you choose (a friend's name, say) shows up in the output.
- **tf's status line** under the tabs: the world, activity, the clock, and
  whatever fields you add with `/status_add`.
- **Worlds** set up in a dialog (Options › Worlds...), kept in your
  `.tfrc` or QtFugue's settings, with **SSL/TLS** and a choice of whether
  the server's certificate is verified.
- **Logins in the system's password manager** (Secret Service, Keychain or
  Credential Manager), if you want them there.

How to use it: **[docs/help.md](docs/help.md)**.

## Building

QtFugue builds with CMake. The scripts below find the libraries, configure,
build and (if asked) test and install.

### Linux and macOS

Install the [libraries](#libraries-and-where-to-get-them) and the tools,
then:

```sh
./build.sh                  # release build in ./build
./build.sh --test           # build, then run the tests
./build.sh --prefix ~/.local --install
./build.sh --qt ~/Qt/6.8.3/gcc_64   # a Qt from the Qt installer
./build.sh --help           # all the options
```

The program is `build/qtfugue` (`build/qtfugue.app` on macOS). It runs
from the build folder: tf's library is copied next to it.

The packages, by system:

| System        | Command |
|---------------|---------|
| openSUSE      | `sudo zypper install cmake ninja gcc-c++ qt6-base-devel zlib-devel hunspell-devel qtkeychain-qt6-devel myspell-en_US` |
| Debian/Ubuntu | `sudo apt install cmake ninja-build g++ qt6-base-dev zlib1g-dev libhunspell-dev qt6keychain-dev hunspell-en-us` |
| Fedora        | `sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel zlib-devel hunspell-devel qtkeychain-qt6-devel hunspell-en-US` |
| macOS         | `xcode-select --install`, then `brew install cmake ninja qt hunspell qtkeychain` |

The last package on each Linux line is an English dictionary. Install
the ones for your languages (search your package manager for
`hunspell-`).

### Windows

**The Windows build has not been tried yet.** The scripts and the engine's
Windows settings are written for it, but expect to fix a few things the
first time.

You need:

1. **Visual Studio 2022** or its free **Build Tools**, with the
   *Desktop development with C++* workload:
   <https://visualstudio.microsoft.com/downloads/>. It includes CMake and
   Ninja.
2. **Qt 6.4 or later** for *MSVC 2022 64-bit*, from the Qt online
   installer: <https://www.qt.io/download-qt-installer-oss> (a free Qt
   account is needed to sign in).
3. **vcpkg** (optional), which builds zlib and Hunspell (listed in
   `vcpkg.json`) during the first configure. Without it QtFugue still
   builds, but without MCCP compression and spell checking:

   ```bat
   git clone https://github.com/microsoft/vcpkg C:\vcpkg
   C:\vcpkg\bootstrap-vcpkg.bat
   setx VCPKG_ROOT C:\vcpkg
   ```

Then, in a new PowerShell window in the source folder:

```powershell
.\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64             # release build in .\build
.\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64 -Test       # and run the tests
.\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64 -Deploy -Dictionaries C:\dicts
```

From `cmd.exe`, use `build.cmd` with the same options. If PowerShell
refuses to run scripts, `build.cmd` gets around that for this script only.

- `-Qt` can be left out if Qt is in `C:\Qt` (the newest MSVC 64-bit Qt 6
  there is used) or `QTDIR` is set.
- `-Vcpkg DIR` gives vcpkg's folder if `VCPKG_ROOT` isn't set.
- `-Deploy` makes `.\dist` (or `-Prefix DIR`): `qtfugue.exe`, tf's
  library, and the Qt and library DLLs it needs, so the folder runs on a
  PC without Qt or vcpkg. `-Dictionaries DIR` copies the `.dic`/`.aff`
  pairs from DIR into it.
- Without vcpkg, zlib and Hunspell you built yourself can be passed to
  CMake: `.\build.ps1 -- "-DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64;C:\libs\hunspell"`.

**The password manager on Windows**: vcpkg's QtKeychain brings a Qt of
its own, so build QtKeychain from source against the installer's Qt
(`cmake -DBUILD_WITH_QT6=ON -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64`,
then install it), and pass its folder after `--`, as above. `-Deploy`
doesn't copy its DLL yet: copy `qt6keychain.dll` next to `qtfugue.exe`.

Windows has no system-wide Hunspell dictionaries. Download them (see
below) and put them in the `dictionaries` folder next to `qtfugue.exe`, or
in `%APPDATA%\QtFugue\QtFugue\dictionaries`.

**MSYS2 (MinGW-w64)** should also work. Install
`mingw-w64-ucrt-x86_64-{cmake,ninja,gcc,qt6-base,zlib,hunspell}` and
run `./build.sh` from the UCRT64 shell. This hasn't been tried either.

### Build options

Pass these to CMake, or after `--` to either script:

| Option                     | Default | Does |
|----------------------------|---------|------|
| `-DQTFUGUE_BUILD_TESTS=OFF`| ON      | Skip building the tests (they need Qt's Test module) |
| `-DQTFUGUE_SPELLING=OFF`   | ON      | Build without spell checking, even if Hunspell is found |
| `-DQTFUGUE_PASSWORD_MANAGER=OFF` | ON | Build without the password manager, even if QtKeychain is found |

zlib, Hunspell and QtKeychain are optional. When CMake doesn't find one,
QtFugue is built without MCCP compression, spell checking or the password
manager, and CMake says so.

## Libraries and where to get them

| Library | Needed for | Where to get it | Licence |
|---------|------------|-----------------|---------|
| **Qt 6.4 or later**: Core, Gui, Widgets, Network (and Test, for the tests) | Everything, including tf's regular expressions; required | Linux: your distribution (`qt6-base-devel`, `qt6-base-dev`, `qt6-qtbase-devel`). macOS: `brew install qt`. Any system: the Qt online installer, <https://www.qt.io/download-qt-installer-oss>. Source: <https://download.qt.io/official_releases/qt/> | LGPL-3.0 (or GPL, or commercial) |
| **zlib** | MCCP (compressed connections); optional | Linux: `zlib-devel` / `zlib1g-dev`. macOS: part of the system. Windows: vcpkg `zlib`. Source: <https://zlib.net/> | zlib |
| **Hunspell** 1.6 or later | Spell checking; optional | Linux: `hunspell-devel` / `libhunspell-dev`. macOS: `brew install hunspell`. Windows: vcpkg `hunspell`. Source: <https://github.com/hunspell/hunspell/releases> | MPL-1.1, GPL-2.0 or LGPL-2.1 (your choice) |
| **QtKeychain** 0.13 or later, built for Qt 6 | Logins in the system's password manager; optional | Linux: `qtkeychain-qt6-devel` (openSUSE, Fedora) / `qt6keychain-dev` (Debian, Ubuntu). macOS: `brew install qtkeychain`. Windows: build it from source with `-DBUILD_WITH_QT6=ON` against the same Qt, then add its install folder to `CMAKE_PREFIX_PATH`. Source: <https://github.com/frankosterfeld/qtkeychain> | BSD-3-Clause |
| **Hunspell dictionaries** (`.dic` + `.aff`) | Spell checking, when QtFugue runs | Linux: your distribution (`hunspell-en-us`, `hunspell-en-US`, `myspell-en_US`, ...). Any system: <https://github.com/LibreOffice/dictionaries> or <https://github.com/wooorm/dictionaries> | Each dictionary has its own |

tf's regular expressions are Qt's (`QRegularExpression`, which is PCRE2
inside Qt), so PCRE2 isn't needed separately: patterns have the same syntax
as in terminal tf, matched as Unicode text when it is UTF-8.

Secure (SSL/TLS) connections go through Qt Network. On Linux Qt uses
**OpenSSL 3** at run time (`libssl`, normally already installed). On Windows
it uses Schannel and on macOS Secure Transport, both part of the system.

The tools:

| Tool | Where to get it |
|------|-----------------|
| **CMake 3.16 or later** | Linux: your distribution. macOS: `brew install cmake`. Windows: part of Visual Studio, or `winget install Kitware.CMake`. All: <https://cmake.org/download/> |
| **Ninja** (optional, faster builds) | Linux: `ninja` / `ninja-build`. macOS: `brew install ninja`. Windows: part of Visual Studio. All: <https://ninja-build.org/> |
| **A C11 and C++17 compiler** | Linux: GCC 9+ or Clang 10+. macOS: Xcode's command line tools (`xcode-select --install`). Windows: Visual Studio 2022 (or Build Tools), workload *Desktop development with C++*, <https://visualstudio.microsoft.com/downloads/> |
| **vcpkg** (Windows) | <https://github.com/microsoft/vcpkg> (see [Windows](#windows)) |

## Tests

`./build.sh --test` (or `.\build.ps1 -Test`) runs four test programs:

- `engine`: tf's engine against fake servers on 127.0.0.1, SSL and the
  status line included.
- `core`: highlight rules, input formats, saved output, input history,
  links, spelling, worlds and macros.
- `gui`: the main window: tabs, typing, highlights, links, history,
  spelling, the Worlds and Macros dialogs and the status line.
- `startup`: the window as tf starts and connects from a `.tfrc`. It is a
  program of its own because tf's engine can run only once per process.

They run with an empty home folder and Qt's test folders, so they never
read your `.tfrc`, settings or saved output, and never connect beyond
127.0.0.1.

## Source layout

| Folder         | What |
|----------------|------|
| `engine/`      | TinyFugue 5.0 beta 8's engine, built as a library (`engine/qt/` holds its configuration for the Qt build, and its regular expressions on Qt's) |
| `tf-lib/`      | tf's macro library (`stdlib.tf` and friends), copied next to the program |
| `src/engine/`  | The bridge between tf's engine and Qt (it runs in its own thread) |
| `src/core/`    | The parts with no window: highlight rules, input formats, history, saved output, links, spelling, `.tfrc` editing |
| `src/ui/`      | The windows and dialogs |
| `tests/`       | The tests |
| `docs/`        | The help |

## Licence

QtFugue is free software under the GNU General Public License, version 3
or later. TinyFugue is copyright 1993-2007 Ken Keys. See
[LICENSE.md](LICENSE.md) for the details, including the libraries'
licences, and [CREDITS](CREDITS) for TinyFugue's authors.
