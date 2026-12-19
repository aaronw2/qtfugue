#!/bin/bash
# Run by build-packages.sh as root in a distribution's container: makes the packages
# from /out/qtfugue-$1.tar.gz, and leaves only them in /out.
set -euo pipefail
version=$1
tarball=/out/qtfugue-$version.tar.gz
. /etc/os-release
jobs=${JOBS:-$(nproc)}
useradd -m builder	# makepkg refuses to run as root, and the tests shouldn't
top=/home/builder/pkg
mkdir $top

as_builder() { chown -R builder $top; su builder -c "cd $top && $1"; }

case "$ID" in
ubuntu|debian)
    export DEBIAN_FRONTEND=noninteractive
    apt-get -qq update
    apt-get -qq install -y dpkg-dev >/dev/null
    tar -xzf "$tarball" -C $top
    src=$top/qtfugue-$version
    cp -r /packaging/debian "$src/debian"
    cat > "$src/debian/changelog" <<END
qtfugue ($version~$ID$VERSION_ID) unstable; urgency=medium

  * See https://github.com/aaronw2/qtfugue

 -- Aaron Williams <aaronw2@users.noreply.github.com>  $(date -R)
END
    apt-get -qq build-dep -y "$src" >/dev/null
    as_builder "cd qtfugue-$version && DEB_BUILD_OPTIONS='parallel=$jobs noautodbgsym' dpkg-buildpackage -b -us -uc"
    cp $top/*.deb /out
    ;;
fedora|opensuse*)
    if [ "$ID" = fedora ]; then
        install=(dnf -y -q install)
    else
        install=(zypper -n -q install --no-recommends)
        zypper -n -q refresh
    fi
    "${install[@]}" rpm-build tar gzip >/dev/null
    sed "s/@VERSION@/$version/" /packaging/rpm/qtfugue.spec > $top/qtfugue.spec
    cp "$tarball" $top
    mapfile -t needs < <(rpmspec -q --buildrequires $top/qtfugue.spec)
    "${install[@]}" "${needs[@]}" >/dev/null
    as_builder "rpmbuild -bb --define '_topdir $top' --define '_sourcedir $top' --define '_smp_mflags -j$jobs' qtfugue.spec"
    cp $top/RPMS/*/*.rpm /out
    ;;
arch)
    sed "s/@VERSION@/$version/" /packaging/arch/PKGBUILD > $top/PKGBUILD
    cp "$tarball" $top
    (. $top/PKGBUILD; pacman -Syu --noconfirm --needed base-devel "${makedepends[@]}") >/dev/null
    as_builder "MAKEFLAGS=-j$jobs CMAKE_BUILD_PARALLEL_LEVEL=$jobs makepkg"
    cp $top/*.pkg.tar.zst /out
    ;;
*)
    echo "no package for $ID" >&2
    exit 1
    ;;
esac
rm "$tarball"
ls -l /out
