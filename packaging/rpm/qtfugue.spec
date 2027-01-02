# For Fedora and openSUSE.  build-packages.sh fills in @VERSION@.
%global debug_package %{nil}

Name:           qtfugue
Version:        @VERSION@
Release:        1%{?dist}
Summary:        MUD client: TinyFugue's engine in a desktop window
License:        GPL-3.0-or-later
URL:            https://github.com/aaronw2/qtfugue
Source0:        qtfugue-%{version}.tar.gz

BuildRequires:  cmake >= 3.16
BuildRequires:  desktop-file-utils
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  openssl
BuildRequires:  python3
BuildRequires:  cmake(Qt6Core) >= 6.4
BuildRequires:  cmake(Qt6Gui)
BuildRequires:  cmake(Qt6Keychain)
BuildRequires:  cmake(Qt6Multimedia)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6Test)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  pkgconfig(hunspell)
BuildRequires:  pkgconfig(libpcre2-8)
%if 0%{?suse_version}
# by name: LibreSSL and AWS-LC have a pkgconfig(openssl) there too, and zypper
# took LibreSSL, whose libraries hardly anyone has
BuildRequires:  libopenssl-devel
%else
BuildRequires:  pkgconfig(openssl)
%endif
BuildRequires:  pkgconfig(zlib)
# the window's tests draw text
%if 0%{?suse_version}
BuildRequires:  dejavu-fonts
%else
BuildRequires:  dejavu-sans-mono-fonts
%endif
Requires:       qtfugue-common = %{version}-%{release}
Recommends:     hunspell
# Qt plays sounds through the PulseAudio protocol, which PipeWire speaks too
Recommends:     (pipewire-pulseaudio or pulseaudio)
%if 0%{?suse_version}
# SSL, which nothing else asks for there
Requires:       qt6-network-tls
%endif

%description
QtFugue is a client for MUDs and MUCKs. It puts the engine of TinyFugue 5.0
beta 8 (worlds, triggers, macros and /commands) in a desktop window, with a
tab for each world, highlights, sounds, spell checking and saved output. It
reads TinyFugue's ~/.tfrc.

%package common
Summary:        Macro library and help of QtFugue and tf
BuildArch:      noarch

%description common
The macro library (tf-lib) and the help that QtFugue and tf, the terminal
program, share.

%package tf
Summary:        TinyFugue, a MUD client for a terminal
Requires:       qtfugue-common = %{version}-%{release}
# the original also installs /usr/bin/tf
Conflicts:      tinyfugue

%description tf
tf is TinyFugue 5.0 beta 8, a scriptable client for MUDs and MUCKs that runs
in a terminal, brought up to date: UTF-8, current OpenSSL and PCRE2, and many
fixes. It doesn't need Qt.

%prep
%autosetup -n qtfugue-%{version}

%build
export CFLAGS="%{optflags}" CXXFLAGS="%{optflags}" LDFLAGS="%{?build_ldflags}"
cmake -S . -B pkgbuild -DFRONTEND=both -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_INSTALL_PREFIX=%{_prefix} -DCMAKE_INSTALL_DOCDIR=share/doc/qtfugue
cmake --build pkgbuild %{?_smp_mflags}

%install
DESTDIR=%{buildroot} cmake --install pkgbuild --strip
# %%doc has these
rm -r %{buildroot}%{_datadir}/doc
desktop-file-validate %{buildroot}%{_datadir}/applications/qtfugue.desktop

%check
export HOME=$PWD/testhome QT_QPA_PLATFORM=offscreen
mkdir -p $HOME
cd pkgbuild && ctest --output-on-failure -j2

%changelog
* Fri Dec 18 2026 Aaron Williams <aaronw2@users.noreply.github.com> - %{version}-1
- See https://github.com/aaronw2/qtfugue

%files
%license LICENSE.md COPYING
%doc README.md CREDITS docs/help.md docs/scripting.md docs/example.tfrc
%{_bindir}/qtfugue
%{_datadir}/applications/qtfugue.desktop
%{_datadir}/icons/hicolor/*/apps/qtfugue.*

%files common
%license LICENSE.md COPYING COPYING.tf
%dir %{_datadir}/qtfugue
%{_datadir}/qtfugue/tf-lib

%files tf
%license LICENSE.md COPYING COPYING.tf
%doc text/README text/CHANGES CREDITS docs/example.tfrc
%{_bindir}/tf
%{_mandir}/man1/tf.1*
