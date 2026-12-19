#!/bin/bash
# Run by build-packages.sh as root in a clean container: installs the packages in
# /out, with only what they say they need, and starts both programs.
set -euo pipefail
. /etc/os-release
case "$ID" in
ubuntu|debian)
    export DEBIAN_FRONTEND=noninteractive
    apt-get -qq update
    apt-get -qq install -y --no-install-recommends /out/*.deb >/dev/null ;;
fedora)
    dnf -y -q install --setopt=install_weak_deps=False /out/*.rpm util-linux >/dev/null ;;
opensuse*)
    zypper -n -q install --no-recommends --allow-unsigned-rpm /out/*.rpm >/dev/null ;;
arch)
    pacman -Syu --noconfirm >/dev/null
    pacman -U --noconfirm /out/*.pkg.tar.zst >/dev/null ;;
esac
useradd -m player
cat > /tmp/check.tf <<'END'
/eval /echo CHECK library %{TFLIBDIR}, $[features("ssl") ? "SSL" : "no SSL"], $[features("MCCPv2") ? "MCCP" : "no MCCP"]
/quit -y
END
echo '/play paper.ogg' > /tmp/play.tf
chmod 644 /tmp/check.tf /tmp/play.tf
fail() { echo "FAIL: $*" >&2; exit 1; }

out=$(su player -c 'TERM=xterm timeout 30 tf -n -f/tmp/check.tf </dev/null 2>&1' | tr -d '\r') || true
grep -ao 'CHECK library.*' <<<"$out" || fail "tf: $out"
grep -aq 'library /usr/.*share/qtfugue/tf-lib, SSL, MCCP' <<<"$out" || fail 'tf is missing something'

su player -c 'QT_QPA_PLATFORM=offscreen timeout 30 qtfugue --version' || fail 'qtfugue --version'
# it plays a sound (to no device), and stays open until the timeout (status 124) unless something is wrong
rc=0
su player -c 'QT_QPA_PLATFORM=offscreen timeout 8 qtfugue -n -f /tmp/play.tf' >/tmp/log 2>&1 || rc=$?
[ $rc = 124 ] || fail "qtfugue ended with status $rc: $(cat /tmp/log)"
libs=$(ldd /usr/bin/qtfugue)
for lib in libQt6Multimedia libqt6keychain libhunspell libz; do
    grep -qi "$lib" <<<"$libs" || fail "qtfugue was built without $lib"
done
compgen -G '/usr/lib*/qt6/plugins/tls/*openssl*' >/dev/null ||
    compgen -G '/usr/lib/*/qt6/plugins/tls/*openssl*' >/dev/null || fail "Qt's SSL plugin isn't installed"
test -s /usr/share/applications/qtfugue.desktop || fail 'no menu entry'
echo "ok: $PRETTY_NAME"
