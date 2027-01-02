# What to install to build QtFugue

This lists everything to download or install before building QtFugue, by
platform. How to run the build is in the [README](../README.md#building).

**Status.** GitHub builds and tests QtFugue on Linux, Windows and macOS (Apple
Silicon and Intel) after every push. On a Mac, nobody has used it on a real
desktop yet.

This is about QtFugue, the window. `tf`, the terminal program, needs only a
C compiler, CMake, pkg-config and PCRE2, and optionally OpenSSL (or LibreSSL) and zlib:
the README has [the commands](../README.md#tf-in-a-terminal).

## At a glance

| What | Needed? | Linux | Windows | macOS |
|------|---------|-------|---------|-------|
| C11 and C++17 compiler | Required | GCC 9+ or Clang 10+ | Visual Studio 2022 (or its Build Tools), or MSYS2's GCC | Xcode, or its command line tools |
| CMake 3.16 or later | Required | Package manager | Comes with Visual Studio | Homebrew |
| Ninja | Optional (faster builds) | Package manager | Comes with Visual Studio | Homebrew |
| Qt 6.4 or later: Core, Gui, Widgets, Network (and Test, for the tests) | Required | Package manager, or the Qt installer | The Qt installer | Homebrew, or the Qt installer |
| zlib | Optional: compressed connections (MCCP) | Package manager | vcpkg | Part of macOS |
| Qt Multimedia | Optional: sounds | Package manager | Qt installer | Homebrew (in `qt`) |
| Hunspell 1.6 or later | Optional: spell checking | Package manager | vcpkg | Homebrew |
| pkg-config | Optional: lets CMake find Hunspell | Usually there already | Not needed (vcpkg) | Homebrew (`pkgconf`) |
| QtKeychain 0.13 or later, for Qt 6 | Optional: logins in the system's password manager | Package manager | Build it from source | Homebrew |
| Hunspell dictionaries (`.dic` + `.aff`) | Optional: needed at run time for spell checking | Package manager | Download | Download |
| OpenSSL 3 | Not needed: Qt uses the system's TLS (see [SSL](#ssl)) | Usually there already | Not needed | Not needed |
| vcpkg | Optional: builds zlib and Hunspell | Not used | Recommended | Not used |

QtFugue still builds when an optional library is missing. It just leaves
out that feature, and CMake's output says which.

PCRE2 isn't needed for QtFugue. tf's regular expressions use Qt's
`QRegularExpression`, which has PCRE2 inside it.

## Linux

### What to install

One command per distribution installs the compiler, the build tools, Qt,
the optional libraries and an English dictionary:

| Distribution | Command |
|--------------|---------|
| openSUSE | `sudo zypper install gcc-c++ cmake ninja qt6-base-devel qt6-multimedia-devel zlib-devel hunspell-devel qtkeychain-qt6-devel myspell-en_US` |
| Debian, Ubuntu | `sudo apt install g++ cmake ninja-build qt6-base-dev qt6-multimedia-dev zlib1g-dev libhunspell-dev qtkeychain-qt6-dev hunspell-en-us` |
| Fedora | `sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtmultimedia-devel zlib-devel hunspell-devel qtkeychain-qt6-devel hunspell-en-US` |
| Arch | `sudo pacman -S gcc cmake ninja qt6-base qt6-multimedia zlib hunspell qtkeychain-qt6 hunspell-en_us` |

- **Package names** are as of 2026. If one isn't found, search for it
  (`zypper se`, `apt search`, `dnf search`, `pacman -Ss`).
- **Dictionaries.** Replace the English one with the languages you want.
  Search your package manager for `hunspell-` or `myspell-`.
- **Qt.** Qt's Test module comes with these Qt packages. If your
  distribution's Qt is older than 6.4, use the Qt online installer
  (<https://www.qt.io/download-qt-installer-oss>, free account needed) and
  run `./build.sh --qt ~/Qt/<version>/gcc_64`.

### Building

`./build.sh` (or `./build.sh --test`). The program is `build/qtfugue`.
`./install.sh` builds and installs it, for you alone or, with `--system`, for
everyone.

## Windows

Two ways: **Visual Studio** (recommended, what `build.ps1` is written for)
or **MSYS2**.

### With Visual Studio

| Download | From | Notes |
|----------|------|-------|
| Visual Studio 2022, or *Build Tools for Visual Studio 2022* | <https://visualstudio.microsoft.com/downloads/> | Choose the *Desktop development with C++* workload. It includes the compiler, CMake and Ninja. |
| Qt 6.4 or later, *MSVC 2022 64-bit* (or *MSVC 2019 64-bit* for older Qt) | The Qt online installer, <https://www.qt.io/download-qt-installer-oss> | A free Qt account is needed to sign in. The default components are enough. |
| vcpkg (optional) | `git clone https://github.com/microsoft/vcpkg C:\vcpkg`, then `C:\vcpkg\bootstrap-vcpkg.bat` and `setx VCPKG_ROOT C:\vcpkg` | Builds zlib and Hunspell from `vcpkg.json` the first time you configure. Without it, QtFugue builds with no compression or spell checking. |
| Inno Setup 6.3 or later (optional) | `winget install JRSoftware.InnoSetup`, or <https://jrsoftware.org/isdl.php> | Makes the setup program: `build.ps1 -Installer`. |
| QtKeychain (optional) | <https://github.com/frankosterfeld/qtkeychain> | Build from source against the installer's Qt: `cmake -DBUILD_WITH_QT6=ON -DCMAKE_PREFIX_PATH=C:\Qt\<version>\msvc2022_64`, then install it. vcpkg's QtKeychain brings a second Qt, so don't use it. Pass its folder to the build after `--`. |
| Hunspell dictionaries (optional) | <https://github.com/LibreOffice/dictionaries> or <https://github.com/wooorm/dictionaries> | Windows has none of its own. **Options › Dictionary › Download Dictionary...** gets one. Or put the `.dic` and `.aff` files in a `dictionaries` folder next to `qtfugue.exe`, or pass `-Dictionaries DIR` to `build.ps1 -Deploy`. |
| Git (to get vcpkg, or the source) | <https://git-scm.com/download/win> or `winget install Git.Git` | |

Build from PowerShell in the source folder:

```powershell
.\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64 -Test
.\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64 -Deploy -Dictionaries C:\dicts
```

`-Deploy` makes `.\dist`, a folder that runs on a PC without Qt. It runs
Qt's `windeployqt`, which is in Qt's `bin` folder and needs no separate
download.

**On the PC that runs it**, install the *Microsoft Visual C++
Redistributable for Visual Studio 2015–2022 (x64)* if it isn't there
already, from <https://aka.ms/vs/17/release/vc_redist.x64.exe>. `-Deploy`
doesn't bundle it. Most PCs already have it.

### With MSYS2 (MinGW-w64)

Install MSYS2 from <https://www.msys2.org/>. Then, in its *UCRT64* shell:

```sh
pacman -S git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base,qt6-multimedia,zlib,hunspell,qtkeychain-qt6}
./build.sh --test
```

Package names change from time to time. If one isn't found, search with
`pacman -Ss <name>`. Without `qtkeychain-qt6`, the password manager is left
out. `build.sh` has no deploy step for MSYS2. To copy Qt's DLLs next to
the program, run Qt's `windeployqt` on `build/qtfugue.exe` (MSYS2 has it
in its Qt tools package).

## macOS

| Install | How | Notes |
|---------|-----|-------|
| Xcode or its command line tools | `xcode-select --install`, or Xcode from the App Store | The compiler and SDK. Qt 6.12 needs Xcode 16 or later. |
| Homebrew | <https://brew.sh/> | For the rest. |
| CMake, Ninja, pkg-config | `brew install cmake ninja pkgconf` | pkg-config is how CMake finds Hunspell. |
| Qt 6 | `brew install qt` | Or use the Qt online installer (<https://www.qt.io/download-qt-installer-oss>) and run `./build.sh --qt ~/Qt/<version>/macos`. |
| Hunspell (optional) | `brew install hunspell` | |
| QtKeychain (optional) | `brew install qtkeychain` | Uses the macOS Keychain. |
| Dictionaries (optional) | <https://github.com/LibreOffice/dictionaries> or <https://github.com/wooorm/dictionaries> | **Options › Dictionary › Download Dictionary...** gets one. Or put the `.dic` and `.aff` files in `~/Library/Spelling`, or have `build.sh --deploy --dictionaries DIR` put them in the app. |

zlib comes with macOS.

In one go:

```sh
xcode-select --install
brew install cmake ninja pkgconf qt hunspell qtkeychain
./build.sh --test
./build.sh --deploy --dmg        # a self-contained qtfugue.app, and a .dmg
```

- **The program.** It's `build/qtfugue.app`. `--deploy` runs Qt's
  `macdeployqt` (with Homebrew's Qt, or the one given with `--qt`), which
  copies Qt into the app so it runs on a Mac without Homebrew.
- **Which Macs.** The app runs on the macOS versions your Qt supports.
  Qt 6.12 needs macOS 14.4 or later. It's built for the Mac you build on,
  Apple Silicon or Intel. For both in one app, use the Qt installer's Qt
  (Homebrew's covers one kind of Mac only) and add
  `-- -DCMAKE_OSX_ARCHITECTURES="x86_64;arm64"`.
- **Opening it.** The app isn't notarized by Apple. On another Mac, macOS
  refuses to open it the first time: choose **System Settings › Privacy &
  Security**, then **Open Anyway**, or run
  `xattr -dr com.apple.quarantine qtfugue.app`.

## SSL

Worlds with SSL need nothing extra to build. Qt picks a TLS backend when
QtFugue runs:

- **Windows:** Schannel, part of Windows.
- **macOS:** Secure Transport, part of macOS.
- **Linux:** OpenSSL 3, which nearly every distribution has installed.

Qt tries OpenSSL first wherever it's present. The Qt installer's builds
need OpenSSL 3 for that backend. Without OpenSSL, they use the system's
backend as listed above.

## Where each library comes from

| Library | Source | Licence |
|---------|--------|---------|
| Qt | <https://www.qt.io/download-qt-installer-oss>, source at <https://download.qt.io/official_releases/qt/> | LGPL-3.0 (or GPL, or commercial) |
| zlib | <https://zlib.net/> | zlib |
| Hunspell | <https://github.com/hunspell/hunspell/releases> | MPL-1.1, GPL-2.0 or LGPL-2.1 (your choice) |
| QtKeychain | <https://github.com/frankosterfeld/qtkeychain> | BSD-3-Clause |
| Dictionaries | <https://github.com/LibreOffice/dictionaries>, <https://github.com/wooorm/dictionaries> | Each has its own |
| CMake | <https://cmake.org/download/> | BSD-3-Clause |
| Ninja | <https://ninja-build.org/> | Apache-2.0 |
| vcpkg | <https://github.com/microsoft/vcpkg> | MIT |
