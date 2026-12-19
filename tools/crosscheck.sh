#!/usr/bin/env bash
# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Compile QtFugue's sources for Windows and macOS from Linux, to catch code
# that only builds on Linux.  It compiles; it doesn't link or run anything.
#
#   tools/crosscheck.sh                 Windows (MinGW, x64) and macOS (arm64, x64)
#   tools/crosscheck.sh x86_64-windows-gnu      one target (a zig target name)
#
# Needs Zig's compiler, which brings Windows' and macOS' C headers: zig on
# the PATH, or "pip install ziglang".  The C++ files are compiled against
# this machine's Qt headers (QT_HEADERS, default /usr/include/qt6), which
# are set up for Linux: their own warnings mean nothing for QtFugue, so
# only errors are shown.  Run from the source folder, after a build in
# ./build (for the generated headers).

set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

if command -v zig >/dev/null 2>&1; then
    zig=(zig)
elif python3 -c 'import ziglang' 2>/dev/null; then
    zig=(python3 -m ziglang)
else
    echo "crosscheck.sh: needs zig (on the PATH, or: pip install ziglang)" >&2
    exit 2
fi
targets=("$@")
[ ${#targets[@]} -eq 0 ] && targets=(x86_64-windows-gnu aarch64-macos x86_64-macos)
qt="${QT_HEADERS:-/usr/include/qt6}"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT

# Linux's Qt has no QtGui/qwindowdefs_win.h; it only names Windows' handles
mkdir -p "$tmp/stub/QtGui"
cat > "$tmp/stub/QtGui/qwindowdefs_win.h" <<'H'
#pragma once
#include <QtGui/qtguiglobal.h>
#define Q_DECLARE_HANDLE(name) struct name##__; typedef struct name##__ *name
Q_DECLARE_HANDLE(HINSTANCE); Q_DECLARE_HANDLE(HDC); Q_DECLARE_HANDLE(HWND);
Q_DECLARE_HANDLE(HFONT); Q_DECLARE_HANDLE(HPEN); Q_DECLARE_HANDLE(HBRUSH);
Q_DECLARE_HANDLE(HBITMAP); Q_DECLARE_HANDLE(HICON); Q_DECLARE_HANDLE(HRGN);
Q_DECLARE_HANDLE(HMONITOR); typedef HICON HCURSOR; typedef long HRESULT;
H

failed=0
for t in "${targets[@]}"; do
    echo "== $t"
    for f in engine/*.c; do
        out=$("${zig[@]}" cc -target "$t" -std=c11 -c -o "$tmp/x.o" -Iengine/qt -Iengine \
              -DQTFUGUE_VERSION='"0"' \
              -Wall -Wno-pointer-sign -Wno-unused-result -Wno-unused-variable \
              -Wno-unused-function -Wno-unused-but-set-variable -Wno-string-plus-int \
              -Wvla -Wgnu -Wno-gnu-zero-variadic-macro-arguments "$f" 2>&1 \
              | grep -E "(error|warning):" | grep -v "argument unused")
        [ -n "$out" ] && { echo "$out"; failed=1; }
    done
    for f in src/*.cpp src/*/*.cpp engine/qt/*.cpp; do
        out=$("${zig[@]}" c++ -target "$t" -std=c++17 -c -o "$tmp/x.o" -fPIC -I"$tmp/stub" \
              -I"$qt" -I"$qt/QtCore" -I"$qt/QtGui" -I"$qt/QtWidgets" -I"$qt/QtNetwork" -I"$qt/QtMultimedia" \
              -Isrc -Iengine -Iengine/qt -Ibuild/qtfugue_app_autogen/include \
              -DQTFUGUE_VERSION='"0"' -DQTFUGUE_KEYCHAIN=0 -DQTFUGUE_HUNSPELL=0 -DQTFUGUE_SOUND=1 "$f" 2>&1 \
              | grep -E "error:")
        [ -n "$out" ] && { echo "$f:"; echo "$out"; failed=1; }
    done
done
[ "$failed" = 0 ] && echo "== no problems"
exit $failed
