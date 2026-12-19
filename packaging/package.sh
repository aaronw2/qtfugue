#!/usr/bin/env bash
# Make packages for Linux distributions, each in a container of its own, then
# install them in a clean one to see that they work. Needs podman or docker.
#
#   packaging/package.sh                 every distribution below
#   packaging/package.sh fedora arch     only these
#
# The packages go to packages/<distribution>/. They are made from the last
# commit: changes that aren't committed are left out. The version is the tag of
# that commit (v0.5.0-beta gives 0.5.0~beta), or CMakeLists.txt's with the
# commit's date.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

declare -A image=(
    [ubuntu-24.04]=docker.io/library/ubuntu:24.04
    [ubuntu-26.04]=docker.io/library/ubuntu:26.04
    [tumbleweed]=registry.opensuse.org/opensuse/tumbleweed:latest
    [fedora]=registry.fedoraproject.org/fedora:latest
    [arch]=docker.io/library/archlinux:latest
)
[ $# -gt 0 ] || set -- ubuntu-24.04 ubuntu-26.04 tumbleweed fedora arch
for d; do
    [ -n "${image[$d]:-}" ] || { echo "package.sh: unknown distribution: $d (one of ${!image[*]})" >&2; exit 2; }
done
engine="${CONTAINER:-$(command -v podman || command -v docker)}" ||
    { echo "package.sh: podman or docker is needed" >&2; exit 1; }

base=$(sed -n 's/^project(QtFugue VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
tag=$(git describe --exact-match --tags --match "v$base*" 2>/dev/null || true)
if [ -n "$tag" ]; then
    version=${tag#v}
    version=${version/-/\~}	# older than the version without it
else
    version="$base~git$(git log -1 --format=%cd --date=format:%Y%m%d).$(git rev-parse --short HEAD)"
fi

for d; do
    out="$PWD/packages/$d"
    rm -rf -- "$out"
    mkdir -p "$out"
    v=$version
    [ "$d" = arch ] && v=${version/\~/}	# 0.5.0beta is older than 0.5.0 there
    git archive --format=tar.gz --prefix="qtfugue-$v/" -o "$out/qtfugue-$v.tar.gz" HEAD
    run=("$engine" run --rm --security-opt label=disable -e "JOBS=${JOBS:-}"
         -v "$PWD/packaging:/packaging:ro" -v "$out:/out")
    echo "== $d: building $v"
    "${run[@]}" "${image[$d]}" bash /packaging/build-in-container.sh "$v"
    echo "== $d: installing it on a clean system"
    "${run[@]}" "${image[$d]}" bash /packaging/check-in-container.sh
    echo "== $d: done"
done
