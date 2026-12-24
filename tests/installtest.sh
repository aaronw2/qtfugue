#!/usr/bin/env bash
# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Tests install.sh in a home of its own: tests/installtest.sh [install.sh's options]
# Settings and a site's local.tf must come through an install, an upgrade and an
# uninstall unchanged. It isn't one of ctest's, as it builds QtFugue again.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
top="$(mktemp -d)"
top="$(cd "$top" && pwd -P)"
trap 'rm -rf -- "${top:?}"' EXIT
export HOME="$top/my home"
unset XDG_CONFIG_HOME XDG_DATA_HOME TFLIBDIR
export QT_QPA_PLATFORM=offscreen TERM=xterm
fail() { echo "FAIL: $*" >&2; exit 1; }
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
prefix="$HOME/.local"
lib="$prefix/share/qtfugue/tf-lib"
app="$HOME/Applications/QtFugue.app"

# settings of someone who used QtFugue before, and another tf
mac=0
config="$HOME/.config/qtfugue" data="$HOME/.local/share/QtFugue/QtFugue"
if [ "$(uname -s)" = Darwin ]; then
    mac=1
    config="$HOME/Library/Preferences/qtfugue" data="$HOME/Library/Application Support/QtFugue/QtFugue"
fi
mkdir -p "$config" "$data/scrollback" "$prefix/bin" "$lib"
mine=("$HOME/.tfrc" "$config/tfrc" "$config/qtfugue.conf" "$data/dictionary.txt"
      "$data/scrollback/a.history" "$lib/local.tf")
for f in "${mine[@]}"; do echo "/set site=${#f}" > "$f"; done
chmod 600 "$config/tfrc"
echo 'another tf' > "$prefix/bin/tf"
settings() { ls -ln "${mine[@]}"; cat "${mine[@]}"; }
before="$(settings)"
unchanged() { [ "$(settings)" = "$before" ] || fail "$1 changed the settings: $(settings)"; }

cat > "$top/check.tf" <<'END'
/eval /echo CHECK %{site} %{TFLIBDIR}
/quit -y
END
runs() {
    local out
    out="$("$prefix/bin/tf" -n -f"$top/check.tf" </dev/null 2>&1 | tr -d '\r')" || true
    grep -aq "CHECK $(sed 's/.*=//' "$lib/local.tf") " <<<"$out" || fail "tf doesn't run, or didn't read local.tf: $out"
    if [ "$mac" = 1 ]; then
        "$app/Contents/MacOS/qtfugue" --version
        codesign --verify --deep --strict "$app"
    else
        "$prefix/bin/qtfugue" --version
    fi
}

echo "== install"
./install.sh --both "$@" > "$top/log" 2>&1 || { cat "$top/log"; fail "install.sh ended with an error"; }
sed -n '/^-- Installing/,$p' "$top/log"
unchanged "installing"
[ "$(cat "$prefix/bin/tf.saved")" = 'another tf' ] || fail "the other tf is gone"
runs
if [ "$mac" = 0 ]; then
    menu="$prefix/share/applications/qtfugue.desktop"
    grep -Fxq "Exec=\"$prefix/bin/qtfugue\"" "$menu" || fail "the menu entry's program"
    if command -v desktop-file-validate >/dev/null; then desktop-file-validate "$menu"; fi
else
    echo '/set app=1' > "$app/Contents/Resources/tf-lib/local.tf"
fi

echo "== upgrade, with a changed library file and one that is no longer part of it"
echo '; mine' >> "$lib/alias.tf"
echo old > "$lib/old.tf"
echo "$(sha256 "$lib/old.tf")  share/qtfugue/tf-lib/old.tf" >> "$prefix/share/qtfugue/installed-files"
./install.sh "$@" > "$top/log" 2>&1 || { cat "$top/log"; fail "upgrading ended with an error"; }
sed -n '/^-- Installing/,$p' "$top/log"
unchanged "upgrading"
runs	# both again, without --both
grep -q '^; mine' "$lib/alias.tf.saved" || fail "the changed alias.tf is gone"
cmp "$lib/alias.tf" tf-lib/alias.tf || fail "alias.tf wasn't upgraded"
[ ! -e "$lib/old.tf" ] || fail "old.tf is still there"
saved="$(find "$prefix" -name '*.saved*' | wc -l | tr -d ' ')"
[ "$saved" = 2 ] || fail "saved $saved files, not 2: $(find "$prefix" -name '*.saved*')"
[ -z "$(find "$prefix" -name '*.new*')" ] || fail "left a temporary file"
if [ "$mac" = 1 ]; then
    grep -q app=1 "$app/Contents/Resources/tf-lib/local.tf" || fail "the app's local.tf is gone"
    rm -f -- "${app:?}/Contents/Resources/tf-lib/local.tf"	# tf has one too
fi

echo "== only one of them"
./install.sh --text "$@" > "$top/log" 2>&1 || { cat "$top/log"; fail "--text ended with an error"; }
[ ! -e "$prefix/bin/qtfugue" ] && [ ! -e "$app" ] || fail "--text left qtfugue"
[ -x "$prefix/bin/tf" ] && [ -f "$lib/stdlib.tf" ] || fail "--text removed tf"
unchanged "--text"

echo "== uninstall"
./install.sh --uninstall
unchanged "uninstalling"
left="$(cd "$prefix" && find . -type f ! -path './share/QtFugue/*' | LC_ALL=C sort | tr '\n' ' ')"
[ "$left" = './bin/tf.saved ./share/qtfugue/tf-lib/alias.tf.saved ./share/qtfugue/tf-lib/local.tf ' ] || fail "left: $left"
if ./install.sh --uninstall 2>/dev/null; then fail "uninstalled twice"; fi
echo "ok"
