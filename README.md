# QtFugue

TinyFugue's engine with a Qt user interface, and TinyFugue itself for a
terminal.

[TinyFugue](https://tinyfugue.sourceforge.net/) (tf) is a long-standing,
scriptable client for MUDs and MUCKs. QtFugue is based on TinyFugue 5.0
beta 8, whose home page is <https://tinyfugue.sourceforge.net/>. It keeps
tf's engine unchanged in what it does (worlds, triggers, macros,
`/commands` and your `.tfrc`) and puts it in a desktop window for Linux,
Windows and macOS.

This repository also builds **`tf`**, the terminal program, brought up to
date for current Linux: see [tf in a terminal](#tf-in-a-terminal). Both
programs share the engine, the macro library and their fixes.

What QtFugue has:

- **A tab per world**, plus tf's own tab. Tab titles show when a world is
  connecting or disconnected, and when it has new text.
- **An input box several lines high**, with tf's history keys (Up/Down,
  Ctrl+P/N, Alt+P/N) and editing keys (Ctrl+A, Ctrl+E, Ctrl+U and so on).
  The lines you send are kept between runs.
- **Send as** Command, Say, Whisper, Page, Spoof, Shout or OOC (Ctrl+1 to
  Ctrl+7), with formats you can change to fit your server, and a counter that warns
  before a line passes the server's limit.
- **New releases**: QtFugue looks for one on GitHub once a day (you can turn
  that off), shows what's new, and installs it on Windows and from its Linux
  packages.
- **Highlights**: colour matching lines or parts of lines. QtFugue edits
  the highlight `/def`s in your `.tfrc` too. Double-click a word in the
  output and right-click it to add it, or to whisper to or page a name.
- **Themes** for the whole window, dark and light, and theme files of your
  own.
- **Command buttons** that send commands with one click, or with a key you
  choose.
- **Saved, searchable output**: the last 20,000 lines of each world are
  kept, and Ctrl+F searches them.
- **Links**: web addresses in the output open in your browser.
- **Spell checking** in the input box with Hunspell, with a choice of
  dictionary.
- **Sounds** when a highlight matches, or from scripts with `/play`.
- **Macros**: commands sent one at a time, a pause apart, that stop when
  a word you choose (a friend's name, say) shows up in the output.
- **tf's status line** under the tabs: the world, activity, the clock, and
  whatever fields you add with `/status_add`.
- **Worlds** added from the World menu, or set up in a dialog, kept in your
  `.tfrc` or QtFugue's settings, with **SSL/TLS** and a choice of whether
  the server's certificate is verified. A self-signed one can be trusted for
  its world.
- **Logins in the system's password manager** (Secret Service, Keychain or
  Credential Manager), if you want them there.
- **Text outside ASCII** is sent as Latin-1 by default, which Fuzzball
  MUCK accepts, or as UTF-8 (Options › Send Text as UTF-8). Text from
  servers is shown in either encoding.

How to use it: **[docs/help.md](docs/help.md)**. Writing scripts for it:
**[docs/scripting.md](docs/scripting.md)**. A `.tfrc` to start from, with worlds,
highlights, a page alert, commands and keys:
**[docs/example.tfrc](docs/example.tfrc)**.

## Installing

| System  | Get |
|---------|-----|
| Debian, Ubuntu, openSUSE, Fedora, Arch Linux | a [package](#linux-packages) |
| Windows | the [setup program](#windows-builds-from-github), for you alone or for everyone, or a zip |
| macOS   | a [disk image](#mac-builds-from-github) |
| Another Linux, or from this source on Linux or macOS | `./install.sh` |

`install.sh` builds the programs and installs them. It needs the
[libraries](#linux-and-macos) that building needs, and says so when one is missing.

```sh
./install.sh                # for you alone, in ~/.local (macOS: ~/Applications)
./install.sh --system       # for everyone, in /usr/local (macOS: /Applications)
./install.sh --both         # tf, the terminal program, too; --text for only tf
./install.sh --uninstall    # remove it (with --system if it was installed so)
./install.sh --help         # all the options
```

Run it as yourself, not with `sudo`: it asks for the password when it needs it.
To upgrade, run it again.

**Your settings stay as they are**, however you install, upgrade or remove
QtFugue: `~/.tfrc`, `~/.config/qtfugue` (`%APPDATA%\QtFugue` on Windows), saved
output and dictionaries. So does `local.tf` in tf's library folder, a system's
own settings for tf. Other files there are replaced; `install.sh` first keeps one
you changed as `<file>.saved`.

## Building

QtFugue builds with CMake. The scripts below find the libraries, configure,
build and (if asked) test and install.

### Linux and macOS

Install the [libraries](#libraries-and-where-to-get-them) and the tools,
then:

```sh
./build.sh                  # release build in ./build
./build.sh --test           # build, then run the tests
./build.sh --text           # tf, the terminal program, instead
./build.sh --both           # both
./build.sh --prefix ~/.local --install
./build.sh --qt ~/Qt/6.8.3/gcc_64   # a Qt from the Qt installer
./build.sh --help           # all the options
```

The program is `build/qtfugue` (`build/qtfugue.app` on macOS). It runs
from the build folder: tf's library is copied next to it. On macOS,
`./build.sh --deploy` puts Qt into the app (with Qt's `macdeployqt`) so it
runs on a Mac without Qt, and `--dmg` makes a disk image of it too.

The packages, by system:

| System        | Command |
|---------------|---------|
| openSUSE      | `sudo zypper install cmake ninja gcc-c++ qt6-base-devel qt6-multimedia-devel zlib-devel hunspell-devel qtkeychain-qt6-devel myspell-en_US` |
| Debian/Ubuntu | `sudo apt install cmake ninja-build g++ qt6-base-dev qt6-multimedia-dev zlib1g-dev libhunspell-dev qtkeychain-qt6-dev hunspell-en-us` |
| Fedora        | `sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel qt6-qtmultimedia-devel zlib-devel hunspell-devel qtkeychain-qt6-devel hunspell-en-US` |
| macOS         | `xcode-select --install`, then `brew install cmake ninja pkgconf qt hunspell qtkeychain` |

The last package on each Linux line is an English dictionary. Install
the ones for your languages (search your package manager for
`hunspell-`).

### Windows

GitHub builds and tests QtFugue this way after every push, and
[keeps the result](#windows-builds-from-github), if you'd rather not build it.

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
- `-Installer` makes a setup program of that folder too,
  `build\QtFugue-setup.exe`. It needs Inno Setup 6:
  `winget install JRSoftware.InnoSetup`.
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

Windows has no system-wide Hunspell dictionaries. **Options › Dictionary ›
Download Dictionary...** gets one and starts using it. Or download the
`.dic` and `.aff` file of a language yourself, from
[LibreOffice's dictionaries](https://github.com/LibreOffice/dictionaries),
and put both in the `dictionaries` folder next to `qtfugue.exe`, or in
`%APPDATA%\QtFugue\QtFugue\dictionaries`.

**MSYS2 (MinGW-w64)** should also work. Install
`mingw-w64-ucrt-x86_64-{cmake,ninja,gcc,qt6-base,qt6-multimedia,zlib,hunspell}` and
run `./build.sh` from the UCRT64 shell. This hasn't been tried.

### Build options

Pass these to CMake, or after `--` to either script:

| Option                     | Default | Does |
|----------------------------|---------|------|
| `-DFRONTEND=text`          | qt      | Which programs to build: `qt`, `text` or `both` |
| `-DTF_SSL=OFF`             | ON      | Build `tf` without SSL, even if OpenSSL or LibreSSL is found |
| `-DQTFUGUE_BUILD_TESTS=OFF`| ON      | Skip building the tests (they need Qt's Test module) |
| `-DQTFUGUE_SPELLING=OFF`   | ON      | Build without spell checking, even if Hunspell is found |
| `-DQTFUGUE_SOUNDS=OFF`     | ON      | Build without sounds, even if Qt Multimedia is found |
| `-DQTFUGUE_PASSWORD_MANAGER=OFF` | ON | Build without the password manager, even if QtKeychain is found |

zlib, Hunspell, Qt Multimedia and QtKeychain are optional. When CMake
doesn't find one, QtFugue is built without MCCP compression, spell checking,
sounds or the password manager, and CMake says so.

### tf in a terminal

`tf` is TinyFugue 5.0 beta 8 for Linux (and probably macOS and the BSDs),
written in C. It doesn't need Qt, only PCRE2 and pkg-config, and OpenSSL (or LibreSSL) for
SSL and zlib for MCCP if you want those:

| System        | Command |
|---------------|---------|
| openSUSE      | `sudo zypper install cmake ninja gcc pkg-config pcre2-devel libopenssl-devel zlib-devel` |
| Debian/Ubuntu | `sudo apt install cmake ninja-build gcc pkg-config libpcre2-dev libssl-dev zlib1g-dev` |
| Fedora        | `sudo dnf install cmake ninja-build gcc pkgconf-pkg-config pcre2-devel openssl-devel zlib-devel` |

```sh
./build.sh --text                                  # build/tf
./build.sh --text --prefix ~/.local --install      # ~/.local/bin/tf
```

Put `/set mouse=on` in your `.tfrc` to scroll with the mouse wheel. (Hold
Shift to select text then.)

It reads the same `~/.tfrc`. `/help` in tf is its manual, and
[text/README](text/README) has the rest. The window's own features (the
dialogs, spelling, saved output and so on) are only in QtFugue.

### Linux packages

The [Releases page](https://github.com/aaronw2/qtfugue/releases) (click
**Assets** under a release to see its files) has packages
for 64-bit PCs. Download the `.deb` or `.rpm` files that end in your
distribution's name (as `-debian-13.deb`), or its `.tar.gz` file, which has all
of them, and unpack it. In a folder with only those packages, run:

| Distribution | Install |
|--------------|---------|
| Debian 12 and 13, Ubuntu 24.04 and 26.04 | `sudo apt install ./*.deb` |
| openSUSE Tumbleweed | `sudo zypper install --allow-unsigned-rpm ./*.rpm` |
| Fedora | `sudo dnf install ./*.rpm` |
| Arch Linux | `sudo pacman -U ./*.pkg.tar.zst` |

For a Raspberry Pi with the 64-bit Raspberry Pi OS, or another 64-bit ARM
computer with Debian, take the files that end in `-debian-12-arm64` (bookworm)
or `-debian-13-arm64` (trixie) and install them as on Debian. `cat
/etc/os-release` says which you have, and `dpkg --print-architecture` says
`arm64` if it's 64-bit. There are none for the 32-bit Raspberry Pi OS.

There are three packages: `qtfugue` is the window, `qtfugue-tf` is `tf` for a
terminal, and both need `qtfugue-common`. To leave one out, name the other two
instead of `*`. The packages aren't signed.

To build them yourself, run `./build-packages.sh`, or `./build-packages.sh deb`
for Debian's and Ubuntu's only and `rpm` for openSUSE's and Fedora's. It builds
and tests each in a container of its distribution, so it runs on any Linux with
podman or docker. The result is in `packages/`.

### Windows builds from GitHub

The [Releases page](https://github.com/aaronw2/qtfugue/releases) (click
**Assets** under a release to see its files) has QtFugue
for 64-bit Windows 10 (1809 or later) and 11:

- `windows-x64-setup.exe` installs it, for you alone or for everyone, with an
  entry in the Start menu. Run a newer one to upgrade; Windows' *Installed apps*
  removes it.
- `windows-x64.zip` needs no installing: unzip it and start `qtfugue.exe` in its
  `QtFugue` folder.

GitHub also builds and tests QtFugue on Windows after every push
([.github/workflows/windows.yml](.github/workflows/windows.yml)). To get a
build newer than the last release, sign in to GitHub, open the newest run
with a green tick on the
[Windows page](https://github.com/aaronw2/qtfugue/actions/workflows/windows.yml)
and download **QtFugue-windows-setup** or **QtFugue-windows-x64** under
*Artifacts*. GitHub keeps these
for 90 days.

This build has spell checking (add a [dictionary](#windows)), sounds and
MCCP compression, but not the password manager. The program isn't signed, so
Windows may warn about it the first time.

### Mac builds from GitHub

The [Releases page](https://github.com/aaronw2/qtfugue/releases) (click
**Assets** under a release to see its files) also has disk
images for macOS 12 or later: `macos-apple-silicon.dmg` for a Mac with an
M-series chip, and `macos-intel.dmg`. Open it and drag QtFugue to Applications.
It isn't signed by Apple, so the first time macOS refuses to open it: choose
**System Settings › Privacy & Security**, then **Open Anyway**.

GitHub builds and tests these after every push too
([.github/workflows/macos.yml](.github/workflows/macos.yml)). They have what the
Windows build has: spell checking, sounds and compression, but not the password
manager. Nobody has used them on a real Mac's desktop yet.

### Publishing a release

Set the version in `CMakeLists.txt`, describe it in
`docs/release-notes.md`, commit, and push a tag named after the version:
`git tag v0.6.1 && git push origin v0.6.1`.

## Libraries and where to get them

[docs/dependencies.md](docs/dependencies.md) lists everything to download
or install for each platform (Linux, Windows and macOS): the compiler and
tools, Qt, the optional libraries (zlib, Hunspell, Qt Multimedia,
QtKeychain),
dictionaries, and what a Windows PC or Mac needs to run the result.

## Tests

`./build.sh --test` (or `.\build.ps1 -Test`) runs these:

- `engine`: tf's engine against fake servers on 127.0.0.1, SSL and the
  status line included.
- `core`: highlight rules, input formats, saved output, input history,
  links, spelling, worlds and macros.
- `gui`: the main window: tabs, typing, highlights, links, history,
  spelling, the Worlds and Macros dialogs and the status line.
- `startup`: the window as tf starts and connects from a `.tfrc`. It is a
  program of its own because tf's engine can run only once per process.
- `tf_net`, for `tf` (Python 3): connections, SSL, and what a hostile server
  may not do.
- `tf_visual` and `tf_line`, for `tf`: typing, editing and UTF-8 in a
  pseudo-terminal. They need Python's `pyte` and `wcwidth` and the
  `en_US.UTF-8` locale, and are left out without them.

They run with an empty home folder and Qt's test folders, so they never
read your `.tfrc`, settings or saved output, and never connect beyond
127.0.0.1.

`tests/installtest.sh` tries `install.sh` in a home folder of its own: that
settings come through an install, an upgrade and an uninstall unchanged.

`tools/crosscheck.sh` compiles the sources for Windows and macOS from
Linux, to catch code that would only build on Linux. It needs Zig's
compiler (`zig` on the `PATH`, or `pip install ziglang`) and a build in
`./build`. It doesn't link or run anything, so it's no substitute for
building on those systems.

## Source layout

| Folder         | What |
|----------------|------|
| `engine/`      | TinyFugue 5.0 beta 8's engine, for both programs (`engine/qt/` holds its configuration for the Qt build, and its regular expressions on Qt's) |
| `text/`        | `tf`: the terminal, its connections and regular expressions (PCRE2) |
| `tf-lib/`      | tf's macro library (`stdlib.tf` and friends), copied next to the programs |
| `src/engine/`  | The bridge between tf's engine and Qt (it runs in its own thread) |
| `src/core/`    | The parts with no window: highlight rules, input formats, history, saved output, links, spelling, `.tfrc` editing |
| `src/ui/`      | The windows and dialogs |
| `tests/`       | The tests |
| `docs/`        | The help |

## Licence

QtFugue is free software under the GNU General Public License, version 3
or later. TinyFugue is copyright 1993-2007 Ken Keys; QtFugue is
copyright 2026 Aaron Williams. See
[LICENSE.md](LICENSE.md) for the details, including the libraries'
licences, and [CREDITS](CREDITS) for the authors of both.
