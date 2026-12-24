#!/usr/bin/env bash
# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build QtFugue from this source and install it (Linux and macOS), for you alone
# or for everyone. Run it again to upgrade.
#
#   ./install.sh               for you alone, in ~/.local
#                              (macOS: the app in ~/Applications)
#   ./install.sh --system      for everyone, in /usr/local (macOS: the app in
#                              /Applications); asks for your password with sudo
#   ./install.sh --prefix DIR  in DIR instead
#   ./install.sh --text        tf, the terminal program, instead: needs no Qt
#   ./install.sh --both        both programs
#   ./install.sh --window      only QtFugue (the default the first time; later
#                              it is what was installed before)
#   ./install.sh --uninstall   remove it; with --system or --prefix DIR if it
#                              was installed so
#   ./install.sh --qt DIR      build with the Qt in DIR
#   ./install.sh --jobs N      run N compilers at once
#
# Your settings are never changed or removed: ~/.tfrc, ~/.config/qtfugue, saved
# output and dictionaries. Nor is tf-lib/local.tf, a system's own settings for
# tf. A file of tf-lib that you changed is kept as FILE.saved, and so is
# another tf program where this one goes.
#
# Anything after "--" goes to CMake, as with build.sh.

set -euo pipefail
umask 022

src="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
usage() { sed -n '/^# Build QtFugue/,/^# Anything after/p' "$src/install.sh" | sed 's/^# \{0,1\}//'; }
fail() { echo "install.sh: $*" >&2; exit 1; }

mac=0
[ "$(uname -s)" = Darwin ] && mac=1

sha256() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum < "$1"; else shasum -a 256 < "$1"; fi |
        cut -d' ' -f1
}

# The list of what was installed: "<sha256>  <path under the prefix>" for each
# file, after "# programs: qt|text|both" and, on macOS, "# app: <folder>".
listname=share/qtfugue/installed-files
heading() { sed -n "s/^# $2: //p" "$1" 2>/dev/null || true; }
listed() { wanted="$2" awk 'substr($0, 67) == ENVIRON["wanted"] { f = 1 } END { exit !f }' "$1"; }
exists() { [ -e "$1" ] || [ -L "$1" ]; }

# move a file out of the way, to a name that is free
save() {
    local to="$1.saved" n=1
    while exists "$to"; do to="$1.saved.$n"; n=$((n + 1)); done
    mv -- "$1" "$to"
    echo "   kept your $1 as ${to##*/}"
}

# ---- the parts that write to the prefix: as root with --system ----

# remove the files that list $1 has and list $2 (may be /dev/null) doesn't
remove_listed() {
    local hash path
    while read -r hash path; do
        if [ "$hash" = "#" ] || listed "$2" "$path" || ! exists "$prefix/$path"; then
            continue
        fi
        if [ -L "$prefix/$path" ] || [ "$(sha256 "$prefix/$path")" != "$hash" ]; then
            echo "   left $prefix/$path: it was changed since it was installed"
        else
            rm -f -- "${prefix:?}/${path:?}"
        fi
    done < "$1"
}

# is_app FOLDER: QtFugue.app, and not something else of that name
is_app() { grep -q org.qtfugue.QtFugue "$1/Contents/Info.plist" 2>/dev/null; }

# from the folder $1, which holds files/, list and perhaps QtFugue.app
copy_files() {
    local stage=$1 old=/dev/null hash path to app oldapp
    if [ -L "$prefix/share/qtfugue/tf-lib" ]; then
        fail "$prefix/share/qtfugue/tf-lib is a link to another folder: remove it first"
    fi
    if [ -f "$prefix/$listname" ]; then old="$prefix/$listname"; fi
    app="$(heading "$stage/list" app)"
    oldapp="$(heading "$old" app)"
    if [ -n "$app" ] && exists "$app" && ! is_app "$app"; then
        fail "$app isn't QtFugue: move it away first"
    fi

    while read -r hash path; do
        [ "$hash" = "#" ] && continue
        to="$prefix/$path"
        if [ -d "$to" ] && [ ! -L "$to" ]; then fail "$to is a folder"; fi
        mkdir -p "$(dirname "$to")"
        if [ -L "$to" ]; then
            save "$to"
        elif [ -e "$to" ] && ! cmp -s "$to" "$stage/files/$path" &&
             ! grep -Fxq -- "$(sha256 "$to")  $path" "$old"; then
            # not as it was installed. Without a list (build.sh --install made
            # it), only these can be someone's own.
            case "$old:$path" in
                /dev/null:share/qtfugue/tf-lib/*|/dev/null:bin/tf|/dev/null:share/man/*) save "$to" ;;
                /dev/null:*) ;;
                *) save "$to" ;;
            esac
        fi
        # under another name first: a running program keeps its own file
        cp -- "$stage/files/$path" "$to.new$$"
        if [ -x "$stage/files/$path" ]; then chmod 755 "$to.new$$"; else chmod 644 "$to.new$$"; fi
        mv -f -- "$to.new$$" "$to"
    done < "$stage/list"

    if [ -n "$app" ]; then
        mkdir -p "$(dirname "$app")"
        rm -rf -- "${app:?}.new"
        cp -R "$stage/QtFugue.app" "$app.new"
        rm -rf -- "${app:?}"
        mv -- "$app.new" "$app"
    elif [ -n "$oldapp" ] && is_app "$oldapp"; then
        rm -rf -- "${oldapp:?}"
    fi
    if [ "$old" != /dev/null ]; then remove_listed "$old" "$stage/list"; fi
    mkdir -p "$prefix/share/qtfugue"
    cp -- "$stage/list" "$prefix/$listname"
    chmod 644 "$prefix/$listname"
    refresh_icons
}

remove_files() {
    local list="$prefix/$listname" app d
    app="$(heading "$list" app)"
    if [ -n "$app" ] && is_app "$app"; then
        # what someone put in the app
        for d in tf-lib/local.tf dictionaries; do
            exists "$app/Contents/Resources/$d" || continue
            mkdir -p "$prefix/share/qtfugue/$(dirname "$d")"
            if exists "$prefix/share/qtfugue/$d"; then save "$prefix/share/qtfugue/$d"; fi
            cp -R "$app/Contents/Resources/$d" "$prefix/share/qtfugue/$d"
        done
        rm -rf -- "${app:?}"
    fi
    remove_listed "$list" /dev/null
    rm -f -- "${prefix:?}/${listname:?}"
    for d in share/qtfugue/tf-lib share/qtfugue share/doc/qtfugue share/doc/tf; do
        [ -d "$prefix/$d" ] || continue
        rmdir -- "$prefix/$d" 2>/dev/null && continue
        [ "$d" = share/qtfugue ] && [ -d "$prefix/share/qtfugue/tf-lib" ] && continue	# said already
        echo "   left in $prefix/$d, not installed by this script:"
        (cd "$prefix/$d" && find . ! -type d | sed 's|^\./|      |')
    done
    if exists "$prefix/bin/tf.saved"; then
        echo "   $prefix/bin/tf.saved is the tf that was there before"
    fi
    refresh_icons
}

# The desktop looks again when the folder's time changes. A cache of the icons is
# updated where there is one, but not made: it would hide icons added later.
refresh_icons() {
    local icons="$prefix/share/icons/hicolor"
    [ -d "$icons" ] || return 0
    touch "$icons" 2>/dev/null || true
    if [ -f "$icons/icon-theme.cache" ] && command -v gtk-update-icon-cache >/dev/null 2>&1; then
        gtk-update-icon-cache -q -t -f "$icons" || true
    fi
}

# this script again, perhaps through sudo
case "${1:-}" in
    --as-root-copy)   prefix="${3:?}"; copy_files "${2:?}"; exit 0 ;;
    --as-root-remove) prefix="${2:?}"; remove_files; exit 0 ;;
esac

# ---- options ----
where=user
prefix=
frontend=
uninstall=0
build=()
extra=()
while [ $# -gt 0 ]; do
    case "$1" in
        --user)       where=user ;;
        --system)     where=system ;;
        -p|--prefix)  where=prefix; prefix="${2:?--prefix needs a folder}"; shift ;;
        --text)       frontend=text ;;
        --both)       frontend=both ;;
        --window)     frontend=qt ;;
        --uninstall)  uninstall=1 ;;
        -q|--qt)      build+=(--qt "${2:?--qt needs a folder}"); shift ;;
        -j|--jobs)    build+=(--jobs "${2:?--jobs needs a number}"); shift ;;
        -h|--help)    usage; exit 0 ;;
        --)           shift; extra=("$@"); break ;;
        *)            echo "install.sh: unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [ "$(id -u)" = 0 ] && [ -n "${SUDO_USER:-}" ] && [ "$SUDO_USER" != root ]; then
    fail "run it without sudo: --system asks for your password when it is needed"
fi
[ -n "${HOME:-}" ] || fail "HOME isn't set"
case "$where" in
    user)   prefix="$HOME/.local"; apps="$HOME/Applications" ;;
    system) prefix=/usr/local; apps=/Applications ;;
    prefix) case "$prefix" in /*) ;; *) prefix="$PWD/$prefix" ;; esac
            while [ "$prefix" != "${prefix%/}" ]; do prefix="${prefix%/}"; done
            [ -n "$prefix" ] || fail "--prefix can't be /"
            apps="$prefix/Applications" ;;
esac

# may this user write there? The nearest folder that exists tells.
sudo=()
d=$prefix
while [ ! -d "$d" ]; do d="$(dirname "$d")"; done
if [ "$(id -u)" != 0 ] && { [ "$where" = system ] || [ ! -w "$d" ]; }; then
    [ "$where" != user ] || fail "you can't write to $d"
    command -v sudo >/dev/null 2>&1 || fail "sudo is needed to write to $prefix (or run this as root)"
    sudo=(sudo)
fi
as_root() {
    if [ ${#sudo[@]} -gt 0 ]; then
        echo "-- $prefix needs root's rights: sudo may ask for your password"
    fi
    ${sudo[@]+"${sudo[@]}"} bash "$src/install.sh" "$@"
}

list="$prefix/$listname"
if [ "$uninstall" = 1 ]; then
    [ -f "$list" ] || fail "nothing installed by this script in $prefix (is it --system, --user or --prefix DIR?)"
    echo "-- Removing QtFugue from $prefix"
    as_root --as-root-remove "$prefix"
    echo "-- Done. Your settings and saved output are still there."
    exit 0
fi

# ---- build, as this user ----
[ -n "$frontend" ] || frontend="$(heading "$list" programs)"
case "$frontend" in
    text|both) option=--$frontend ;;
    *)         frontend=qt; option=--window ;;
esac

# a build folder of its own: ./build is for working on QtFugue
builddir="$src/build-install"
"$src/build.sh" "$option" --build-dir "$builddir" --prefix "$prefix" ${build[@]+"${build[@]}"} -- \
    -DQTFUGUE_BUILD_TESTS=OFF -DCMAKE_INSTALL_DOCDIR=share/doc/qtfugue \
    -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=ON ${extra[@]+"${extra[@]}"}

stage="$(mktemp -d)"
trap 'rm -rf -- "${stage:?}"' EXIT
strip=--strip
[ "$mac" = 1 ] && strip=	# it would undo the signature
DESTDIR="$stage/root" cmake --install "$builddir" $strip >/dev/null
files="$stage/files"
mv -- "$stage/root$prefix" "$files"

echo "# programs: $frontend" > "$stage/list"
app=
if [ -d "$files/qtfugue.app" ]; then
    app="$apps/QtFugue.app"
    mv -- "$files/qtfugue.app" "$stage/QtFugue.app"
    # what someone put in the app that is there now
    for d in tf-lib/local.tf dictionaries; do
        if is_app "$app" && [ -e "$app/Contents/Resources/$d" ]; then
            cp -R "$app/Contents/Resources/$d" "$stage/QtFugue.app/Contents/Resources/$d"
        fi
    done
    codesign --force --deep --sign - "$stage/QtFugue.app"
    echo "# app: $app" >> "$stage/list"
fi
menu="$files/share/applications/qtfugue.desktop"
if [ -f "$menu" ]; then
    # the desktop may not know this bin folder
    program="$prefix/bin/qtfugue" awk '
        /^Exec=/ { print "Exec=\"" ENVIRON["program"] "\""; next } { print }' "$menu" > "$menu.new"
    mv -- "$menu.new" "$menu"
fi
(cd "$files" && find . -type f | sed 's|^\./||' | LC_ALL=C sort) > "$stage/names"
while read -r f; do
    echo "$(sha256 "$files/$f")  $f"
done < "$stage/names" >> "$stage/list"

# ---- install ----
echo "-- Installing in $prefix"
as_root --as-root-copy "$stage" "$prefix"

# ---- what to know ----
echo
echo "-- Installed:"
if [ -n "$app" ]; then echo "   $app"; fi
names=
for p in qtfugue tf; do
    [ -f "$files/bin/$p" ] || continue
    echo "   $prefix/bin/$p"
    names="$names $p"
done
config="${XDG_CONFIG_HOME:-$HOME/.config}/qtfugue"
[ "$mac" = 1 ] && config="$HOME/Library/Preferences/qtfugue"
for f in "$config" "$HOME/.tfrc"; do
    if [ -e "$f" ]; then echo "   $f is as it was"; fi
done
for p in $names; do
    found="$(command -v "$p" || true)"
    if [ -z "$found" ]; then
        echo "   $prefix/bin isn't in your PATH: add it to run $p by its name"
    elif [ "$found" != "$prefix/bin/$p" ]; then
        echo "   \"$p\" still starts another one, $found: it comes first in your PATH"
    fi
done
again="./install.sh --uninstall"
case "$where" in system) again="$again --system" ;; prefix) again="$again --prefix $prefix" ;; esac
echo "   To remove it: $again"
