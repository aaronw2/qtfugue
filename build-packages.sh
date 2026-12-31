#!/usr/bin/env bash
# Build the Linux packages of QtFugue and tf: .deb for Debian and Ubuntu, .rpm for
# openSUSE and Fedora, and Arch Linux's. Each is built and tested in a container of its
# distribution, then installed in a clean one to see that it works, so this runs
# on any Linux. It needs podman or docker, and downloads a few GB the first time.
#
#   ./build-packages.sh                 all of them
#   ./build-packages.sh deb             Debian 12 and 13, Ubuntu 24.04 and 26.04
#   ./build-packages.sh rpm             openSUSE Tumbleweed and Fedora
#   ./build-packages.sh fedora arch     only these (debian-12, debian-13,
#                                       ubuntu-24.04, ubuntu-26.04, tumbleweed,
#                                       fedora, arch)
#   ./build-packages.sh -p 2 ...        two at a time (more needs more memory)
#   ./build-packages.sh -j 4 ...        four compilers for each (default: one
#                                       for each processor)
#
# The packages go to packages/<distribution>/, and with -p, what each build
# printed to packages/<distribution>.log. They are made from the last
# commit: changes that aren't committed are left out. The version is the tag of
# that commit (v0.5.1-beta gives 0.5.1~beta), or CMakeLists.txt's with the
# commit's date. The recipes are in packaging/.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

usage() { sed -n '/^# Build the Linux/,/^set -/p' "$0" | sed '$d; s/^# \{0,1\}//'; }
parallel=1
wanted=()
while [ $# -gt 0 ]; do
    case "$1" in
        -p|--parallel) parallel="${2:?-p needs a number}"; shift ;;
        -j|--jobs)     export JOBS="${2:?-j needs a number}"; shift ;;
        -h|--help)     usage; exit 0 ;;
        -*)            echo "build-packages.sh: unknown option: $1" >&2; usage >&2; exit 2 ;;
        all)           wanted+=(debian-12 debian-13 ubuntu-24.04 ubuntu-26.04 tumbleweed fedora arch) ;;
        deb)           wanted+=(debian-12 debian-13 ubuntu-24.04 ubuntu-26.04) ;;
        rpm)           wanted+=(tumbleweed fedora) ;;
        *)             wanted+=("$1") ;;
    esac
    shift
done
[ ${#wanted[@]} -gt 0 ] || wanted=(debian-12 debian-13 ubuntu-24.04 ubuntu-26.04 tumbleweed fedora arch)

declare -A image=(
    [debian-12]=docker.io/library/debian:12
    [debian-13]=docker.io/library/debian:13
    [ubuntu-24.04]=docker.io/library/ubuntu:24.04
    [ubuntu-26.04]=docker.io/library/ubuntu:26.04
    [tumbleweed]=registry.opensuse.org/opensuse/tumbleweed:latest
    [fedora]=registry.fedoraproject.org/fedora:latest
    [arch]=docker.io/library/archlinux:latest
)
for d in "${wanted[@]}"; do
    [ -n "${image[$d]:-}" ] || { echo "build-packages.sh: unknown distribution: $d (one of ${!image[*]})" >&2; exit 2; }
done
engine="${CONTAINER:-$(command -v podman || command -v docker)}" ||
    { echo "build-packages.sh: podman or docker is needed" >&2; exit 1; }

base=$(sed -n 's/^project(QtFugue VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
tag=$(git describe --exact-match --tags --match "v$base*" 2>/dev/null || true)
if [ -n "$tag" ]; then
    version=${tag#v}
    version=${version/-/\~}	# older than the version without it
else
    version="$base~git$(git log -1 --format=%cd --date=format:%Y%m%d).$(git rev-parse --short HEAD)"
fi

build() {
    local d=$1 v out run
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
}

if [ "$parallel" = 1 ]; then
    for d in "${wanted[@]}"; do build "$d"; done
    exit 0
fi
# a subshell of its own for each, so that one that fails doesn't end the rest
failed=0
declare -A running=()
finish_one() {
    local pid rc=0
    wait -n -p pid "${!running[@]}" || rc=$?
    if [ $rc = 0 ]; then
        echo "== ${running[$pid]}: done"
    else
        echo "== ${running[$pid]}: FAILED: see packages/${running[$pid]}.log" >&2
        failed=1
    fi
    unset "running[$pid]"
}
mkdir -p packages
for d in "${wanted[@]}"; do
    [ ${#running[@]} -lt "$parallel" ] || finish_one
    echo "== $d: building"
    (set -e; build "$d") > "packages/$d.log" 2>&1 &
    running[$!]=$d
done
while [ ${#running[@]} -gt 0 ]; do finish_one; done
exit $failed
