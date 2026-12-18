#!/usr/bin/env bash
# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build QtFugue with CMake (Linux and macOS).
#
#   ./build.sh                 release build in ./build
#   ./build.sh --debug         debug build in ./build-debug
#   ./build.sh --test          build, then run the tests
#   ./build.sh --clean         remove the build folder first
#   ./build.sh --qt DIR        use the Qt in DIR (e.g. ~/Qt/6.4.3/gcc_64)
#   ./build.sh --prefix DIR --install
#                              install into DIR (nothing is installed otherwise)
#
# Anything after "--" goes to CMake, e.g. ./build.sh -- -DQTFUGUE_BUILD_TESTS=OFF

set -euo pipefail

src="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
type=Release
builddir=
clean=0
test=0
install=0
prefix=
qtdir=
jobs=
extra=()

usage() { sed -n '4,16p' "$0" | sed 's/^# \{0,1\}//'; }

while [ $# -gt 0 ]; do
    case "$1" in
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
        -h|--help)    usage; exit 0 ;;
        --)           shift; extra=("$@"); break ;;
        *)            echo "build.sh: unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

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
    echo "  macOS: brew install cmake ninja" >&2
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
[ -n "$qtdir" ] && args+=(-DCMAKE_PREFIX_PATH="$qtdir")
[ -n "$prefix" ] && args+=(-DCMAKE_INSTALL_PREFIX="$prefix")
[ "$test" = 1 ] && args+=(-DQTFUGUE_BUILD_TESTS=ON)
args+=(-DCMAKE_EXPORT_COMPILE_COMMANDS=ON)

echo "-- Configuring ($type) in $builddir"
if ! cmake "${args[@]}" "${extra[@]}"; then
    cat >&2 <<'EOF'

build.sh: CMake couldn't configure QtFugue. It needs Qt 6.4 or later
(Core, Gui, Widgets, Network, and Test for the tests) and, optionally,
zlib, Hunspell (spell checking) and QtKeychain (password manager):
  openSUSE:      sudo zypper install qt6-base-devel zlib-devel hunspell-devel qtkeychain-qt6-devel
  Debian/Ubuntu: sudo apt install qt6-base-dev zlib1g-dev libhunspell-dev qt6keychain-dev
  Fedora:        sudo dnf install qt6-qtbase-devel zlib-devel hunspell-devel qtkeychain-qt6-devel
  macOS:         brew install qt hunspell qtkeychain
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

app="$builddir/qtfugue"
[ -d "$builddir/qtfugue.app" ] && app="$builddir/qtfugue.app/Contents/MacOS/qtfugue"
echo "-- Done: $app"
