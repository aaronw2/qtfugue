#!/usr/bin/env bash
# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build QtFugue, and tf for a terminal, with CMake (Linux and macOS).
#
#   ./build.sh                 release build in ./build
#   ./build.sh --text          tf, the terminal program, instead: needs no Qt
#   ./build.sh --both          both programs
#   ./build.sh --debug         debug build in ./build-debug
#   ./build.sh --test          build, then run the tests
#   ./build.sh --clean         remove the build folder first
#   ./build.sh --qt DIR        use the Qt in DIR (e.g. ~/Qt/6.4.3/gcc_64)
#   ./build.sh --prefix DIR --install
#                              install into DIR (nothing is installed otherwise)
#   ./build.sh --deploy        macOS: put Qt in qtfugue.app (macdeployqt), so
#                              it runs on a Mac without Qt; --dmg makes a .dmg
#                              too, --dictionaries DIR copies .dic/.aff files
#
# Anything after "--" goes to CMake, e.g. ./build.sh -- -DQTFUGUE_BUILD_TESTS=OFF

set -euo pipefail

src="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
type=Release
frontend=
builddir=
clean=0
test=0
install=0
prefix=
qtdir=
jobs=
deploy=0
dmg=0
dictionaries=
extra=()

usage() { sed -n '4,21p' "$0" | sed 's/^# \{0,1\}//'; }

while [ $# -gt 0 ]; do
    case "$1" in
        --text)       frontend=text ;;
        --both)       frontend=both ;;
        --window)     frontend=qt ;;
        -d|--debug)   type=Debug ;;
        -r|--release) type=Release ;;
        --relwithdebinfo) type=RelWithDebInfo ;;
        -c|--clean)   clean=1 ;;
        -t|--test)    test=1 ;;
        -i|--install) install=1 ;;
        -p|--prefix)  prefix="${2:?--prefix needs a folder}"; shift ;;
        -q|--qt)      qtdir="${2:?--qt needs a folder}"; shift ;;
        -B|--build-dir) builddir="${2:?--build-dir needs a folder}"; shift ;;
        -j|--jobs)    jobs="${2:?--jobs needs a number}"; shift ;;
        --deploy)     deploy=1 ;;
        --dmg)        deploy=1; dmg=1 ;;
        --dictionaries) dictionaries="${2:?--dictionaries needs a folder}"; shift ;;
        -h|--help)    usage; exit 0 ;;
        --)           shift; extra=("$@"); break ;;
        *)            echo "build.sh: unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [ "$deploy" = 1 ] && [ "$frontend" = text ]; then
    echo "build.sh: --deploy puts Qt in qtfugue.app: tf has none." >&2
    exit 2
fi
if [ "$deploy" = 1 ] && [ "$(uname -s)" != Darwin ]; then
    echo "build.sh: --deploy is for macOS (on Linux, install with --install)." >&2
    exit 2
fi

if [ -z "$builddir" ]; then
    case "$type" in
        Release) builddir="$src/build" ;;
        *)       builddir="$src/build-$(echo "$type" | tr '[:upper:]' '[:lower:]')" ;;
    esac
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "build.sh: CMake 3.16 or later is needed." >&2
    echo "  openSUSE: sudo zypper install cmake ninja" >&2
    echo "  Debian/Ubuntu: sudo apt install cmake ninja-build" >&2
    echo "  Fedora: sudo dnf install cmake ninja-build" >&2
    echo "  macOS: brew install cmake ninja pkgconf" >&2
    exit 1
fi

if [ "$clean" = 1 ] && [ -d "$builddir" ]; then
    echo "-- Removing $builddir"
    rm -rf -- "$builddir"
fi

args=(-S "$src" -B "$builddir" -DCMAKE_BUILD_TYPE="$type")
# Ninja when there is one, and only for a new build folder (CMake can't
# change the generator of an existing one)
if [ ! -f "$builddir/CMakeCache.txt" ] && command -v ninja >/dev/null 2>&1; then
    args+=(-G Ninja)
fi
[ -n "$frontend" ] && args+=(-DFRONTEND="$frontend")
[ -n "$qtdir" ] && args+=(-DCMAKE_PREFIX_PATH="$qtdir")
[ -n "$prefix" ] && args+=(-DCMAKE_INSTALL_PREFIX="$prefix")
[ "$test" = 1 ] && args+=(-DQTFUGUE_BUILD_TESTS=ON)
args+=(-DCMAKE_EXPORT_COMPILE_COMMANDS=ON)

echo "-- Configuring ($type) in $builddir"
if ! cmake "${args[@]}" ${extra[@]+"${extra[@]}"}; then
    cat >&2 <<'EOF'

build.sh: CMake couldn't configure the build. QtFugue needs Qt 6.4 or later
(Core, Gui, Widgets, Network, and Test for the tests) and, optionally,
zlib, Hunspell (spell checking), Qt Multimedia (sounds) and QtKeychain
(password manager):
  openSUSE:      sudo zypper install qt6-base-devel qt6-multimedia-devel zlib-devel hunspell-devel qtkeychain-qt6-devel
  Debian/Ubuntu: sudo apt install qt6-base-dev qt6-multimedia-dev zlib1g-dev libhunspell-dev qtkeychain-qt6-dev
  Fedora:        sudo dnf install qt6-qtbase-devel qt6-qtmultimedia-devel zlib-devel hunspell-devel qtkeychain-qt6-devel
  macOS:         brew install qt hunspell qtkeychain pkgconf
tf, the terminal program (--text), needs PCRE2 and pkg-config instead, and
optionally OpenSSL or LibreSSL (SSL) and zlib:
  openSUSE:      sudo zypper install pkg-config pcre2-devel libopenssl-devel zlib-devel
  Debian/Ubuntu: sudo apt install pkg-config libpcre2-dev libssl-dev zlib1g-dev
  Fedora:        sudo dnf install pkgconf-pkg-config pcre2-devel openssl-devel zlib-devel
  macOS:         brew install pcre2 openssl pkgconf
A Qt from the Qt installer: ./build.sh --qt ~/Qt/<version>/<compiler>
EOF
    exit 1
fi

if [ -z "$jobs" ]; then
    jobs="$(getconf _NPROCESSORS_ONLN 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
fi

echo "-- Building"
cmake --build "$builddir" --parallel "$jobs"

if [ "$test" = 1 ]; then
    echo "-- Testing"
    # The tests use fake servers on 127.0.0.1 and an empty home, so they
    # never read your ~/.tfrc or connect anywhere else.
    testhome="$(mktemp -d)"
    trap 'rm -rf -- "$testhome"' EXIT
    (cd "$builddir" && HOME="$testhome" QT_QPA_PLATFORM=offscreen \
        ctest --output-on-failure)
fi

if [ "$install" = 1 ]; then
    echo "-- Installing"
    cmake --install "$builddir"
fi

if [ "$deploy" = 1 ]; then
    bundle="$builddir/qtfugue.app"
    # macdeployqt: with the Qt given, else on the PATH, else Homebrew's
    deployqt=
    [ -n "$qtdir" ] && [ -x "$qtdir/bin/macdeployqt" ] && deployqt="$qtdir/bin/macdeployqt"
    [ -z "$deployqt" ] && deployqt="$(command -v macdeployqt 2>/dev/null || true)"
    if [ -z "$deployqt" ] && command -v brew >/dev/null 2>&1; then
        b="$(brew --prefix qt 2>/dev/null || true)/bin/macdeployqt"
        [ -x "$b" ] && deployqt="$b"
    fi
    if [ -z "$deployqt" ]; then
        echo "build.sh: macdeployqt wasn't found: give Qt's folder with --qt." >&2
        exit 1
    fi
    if [ -n "$dictionaries" ]; then
        mkdir -p "$bundle/Contents/Resources/dictionaries"
        cp "$dictionaries"/*.dic "$dictionaries"/*.aff "$bundle/Contents/Resources/dictionaries/"
    fi
    echo "-- Deploying Qt into $bundle"
    "$deployqt" "$bundle"
    # changed by that, so signed again: without Apple's certificate, but
    # Apple Silicon runs nothing unsigned
    codesign --force --deep --sign - "$bundle"
    codesign --verify --deep --strict "$bundle"
    if [ "$dmg" = 1 ]; then
        echo "-- Making $builddir/qtfugue.dmg"
        image="$(mktemp -d)"
        cp -R "$bundle" "$image/QtFugue.app"
        cp "$src/COPYING" "$src/COPYING.tf" "$src/LICENSE.md" "$src/CREDITS" "$image/"
        ln -s /Applications "$image/Applications"
        # "Resource busy" when macOS is still looking at the files: wait for it
        for try in 1 2 3 4 5; do
            hdiutil create -volname QtFugue -srcfolder "$image" -ov -format UDZO "$builddir/qtfugue.dmg" && break
            [ "$try" = 5 ] && exit 1
            sleep $((try * 3))
        done
        rm -rf -- "$image"
    fi
fi

app="$builddir/qtfugue"
[ -d "$builddir/qtfugue.app" ] && app="$builddir/qtfugue.app/Contents/MacOS/qtfugue"
for p in "$app" "$builddir/tf"; do
    [ -x "$p" ] && echo "-- Done: $p"
done
exit 0
