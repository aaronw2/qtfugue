#!/usr/bin/env bash
# Put files in the release of the tag being built ($TAG), making the release if
# it isn't there yet: publish.sh FILE...  The Windows, Linux and macOS
# workflows all run this, whichever is done first.
set -euo pipefail
version=$(sed -n 's/^project(QtFugue VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
case "$TAG" in
    "v$version"|"v$version"-*) ;;
    *) echo "::error::the tag is $TAG, but CMakeLists.txt says $version"; exit 1 ;;
esac
pre=
case "$TAG" in *-*) pre=--prerelease ;; esac
if ! gh release view "$TAG" >/dev/null 2>&1; then
    # no harm if another workflow makes it first: the upload tells
    gh release create "$TAG" --verify-tag $pre --title "QtFugue ${TAG#v}" \
        --notes-file docs/release-notes.md || true
fi
gh release upload "$TAG" "$@" --clobber
