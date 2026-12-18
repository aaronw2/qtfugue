dnl  TinyFugue - programmable mud client
dnl  Copyright (C) 1994-2007 Ken Keys
dnl
dnl  TinyFugue (aka "tf") is protected under the terms of the GNU
dnl  General Public License.  See the file "COPYING" for details.
dnl
dnl  Process this file with autoconf to produce configure.

AC_PREREQ([2.69])
AC_INIT([TinyFugue], [5.0b8], [], [tf])
AC_CONFIG_SRCDIR([src/tf.h])
AC_CONFIG_HEADERS([src/tfconfig.h])
AC_CONFIG_MACRO_DIR([m4])

TFVER=50b8
TFVERSION=`sed -n -e '/Fugue version/s/^.*"\(.*\)".*$/\1/p' $srcdir/src/main.c`
AC_SUBST([TFVERSION])
AC_MSG_NOTICE([Configuring $TFVERSION])

dnl ########### options ############

# Installation
AC_ARG_ENABLE([version],
    [AS_HELP_STRING([--enable-version],
	[insert the version number into the names of installed files
	 (like --program-suffix=-${TFVER})])],
    [], [enable_version=no])
AC_ARG_ENABLE([symlink],
    [AS_HELP_STRING([--enable-symlink@<:@=NAME@:>@],
	[make a symlink NAME to the executable @<:@BINDIR/tf@:>@])],
    [], [enable_symlink=no])
AC_ARG_ENABLE([core],
    [AS_HELP_STRING([--enable-core], [allow core dumps (for debugging)])],
    [], [enable_core=no])
AC_ARG_ENABLE([development],
    [AS_HELP_STRING([--enable-development],
	[developer build: core dumps, assertions, and more warnings])],
    [], [enable_development=no])

# Features
AC_ARG_ENABLE([ssl],
    [AS_HELP_STRING([--disable-ssl], [disable SSL support (OpenSSL)])],
    [], [enable_ssl=yes])
AC_ARG_ENABLE([inet6],
    [AS_HELP_STRING([--disable-inet6], [disable IPv6 support])],
    [], [enable_inet6=yes])
AC_ARG_ENABLE([mccp],
    [AS_HELP_STRING([--disable-mccp],
	[disable MUD Client Compression Protocol (zlib)])],
    [], [enable_mccp=yes])
AC_ARG_ENABLE([termcap],
    [AS_HELP_STRING([--disable-termcap],
	[use hardcoded vt100 codes instead of termcap])
AS_HELP_STRING([--enable-termcap=LIB],
	[take termcap functions from library LIB (e.g. "tinfo")])],
    [], [enable_termcap=yes])
AC_ARG_ENABLE([256colors],
    [AS_HELP_STRING([--disable-256colors],
	[disable 256 color support (uses less memory)])],
    [], [enable_256colors=yes])
AC_ARG_ENABLE([mailcheck],
    [AS_HELP_STRING([--disable-mailcheck], [disable mail checking])
AS_HELP_STRING([--enable-mailcheck=DIR],
	[check for mail in directory DIR (if the guess is wrong)])],
    [], [enable_mailcheck=yes])
AC_ARG_ENABLE([history],
    [AS_HELP_STRING([--disable-history],
	[disable /recall and other history features])],
    [], [enable_history=yes])
AC_ARG_ENABLE([process],
    [AS_HELP_STRING([--disable-process], [disable /quote and /repeat])],
    [], [enable_process=yes])
AC_ARG_ENABLE([float],
    [AS_HELP_STRING([--disable-float],
	[disable floating point arithmetic and functions])],
    [], [enable_float=yes])

if test "$enable_development" = "yes"; then
    AC_MSG_NOTICE([Development version.])
    enable_core=yes
else
    AC_DEFINE([NDEBUG], [1], [Define to disable assertions.])
fi

if test "$enable_core" = "yes"; then
    AC_MSG_NOTICE([Core dumps enabled.])
else
    AC_DEFINE([DISABLE_CORE], [1], [Define to disable core dumps.])
fi

UNAME=`{ uname -s && uname -v && uname -r || uname -a; } 2>/dev/null`
UNAME=`echo $UNAME`  # remove newlines
AC_SUBST([UNAME])

dnl ########### programs ############

AC_PROG_CC
AS_IF([test "$ac_prog_cc_stdc" = "no"],
    [AC_MSG_ERROR([TF needs a C99 compiler.])])
AC_USE_SYSTEM_EXTENSIONS
AC_PROG_LN_S
PKG_PROG_PKG_CONFIG

# Warnings that GCC and Clang both understand.  The ones turned off are
# about deliberate habits of tf's code, not about bugs.
WARNFLAGS=""
if test "$GCC" = "yes"; then
    WARNFLAGS="-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-sign-compare"
    if test "$enable_development" = "yes"; then
	WARNFLAGS="$WARNFLAGS -Wsign-compare -Wformat=2 -Wno-format-nonliteral"
    fi
fi
AC_SUBST([WARNFLAGS])

dnl ########### libraries ############

AC_SEARCH_LIBS([setlocale], [intl], [],
    [AC_MSG_ERROR([TF needs setlocale().])])

dnl ### PCRE2 (required)
PKG_CHECK_MODULES([PCRE2], [libpcre2-8], [],
    [AC_CHECK_LIB([pcre2-8], [pcre2_compile_8],
	[PCRE2_CFLAGS=""; PCRE2_LIBS="-lpcre2-8"],
	[AC_MSG_ERROR([[TF needs PCRE2 (libpcre2-8): install the PCRE2 development package (e.g. "libpcre2-dev" or "pcre2-devel").]])])])
save_CPPFLAGS="$CPPFLAGS"
CPPFLAGS="$CPPFLAGS $PCRE2_CFLAGS"
AC_CHECK_HEADER([pcre2.h], [],
    [AC_MSG_ERROR([[TF needs pcre2.h, from the PCRE2 development package.]])],
    [#define PCRE2_CODE_UNIT_WIDTH 8])
CPPFLAGS="$save_CPPFLAGS"

dnl ### OpenSSL (optional)
if test "$enable_ssl" = "yes"; then
    PKG_CHECK_MODULES([SSL], [openssl],
	[AC_DEFINE([HAVE_SSL], [1], [Define for SSL support.])],
	[AC_CHECK_LIB([ssl], [SSL_new],
	    [SSL_CFLAGS=""; SSL_LIBS="-lssl -lcrypto"
	     AC_DEFINE([HAVE_SSL], [1], [Define for SSL support.])],
	    [AC_MSG_WARN([OpenSSL not found; SSL support will not be enabled.])
	     enable_ssl=no],
	    [-lcrypto])])
fi

dnl ### zlib, for MCCP (optional)
if test "$enable_mccp" = "yes"; then
    PKG_CHECK_MODULES([ZLIB], [zlib],
	[AC_DEFINE([HAVE_MCCP], [1], [Define for MCCP support.])],
	[AC_CHECK_LIB([z], [inflate],
	    [ZLIB_CFLAGS=""; ZLIB_LIBS="-lz"
	     AC_DEFINE([HAVE_MCCP], [1], [Define for MCCP support.])],
	    [AC_MSG_WARN([zlib not found; MCCP will not be enabled.])
	     enable_mccp=no])])
fi

dnl ### termcap
if test "$enable_termcap" = "no"; then
    AC_DEFINE([HARDCODE], [TERM_vt100],
	[Define to the terminal whose codes are hardcoded, without termcap.])
else
    if test "$enable_termcap" = "yes"; then enable_termcap=""; fi
    AC_SEARCH_LIBS([tgetent], [$enable_termcap tinfo ncursesw ncurses termcap curses],
	[AC_DEFINE([TERMCAP], [1], [Define to use termcap.])],
	[AC_DEFINE([HARDCODE], [TERM_vt100])
	 AC_MSG_WARN([No termcap library found; hardcoding vt100 codes.])
	 enable_termcap=no])
fi

if test "$enable_256colors" = "yes"; then
    AC_DEFINE([NCOLORS], [256], [Number of colors.])
else
    AC_DEFINE([NCOLORS], [16])
fi

if test "$enable_float" = "yes"; then
    AC_SEARCH_LIBS([sqrt], [m])
fi

dnl ########### system ############

dnl ### Find mail directory by looking at $MAIL, then in the usual places.
if test "$enable_mailcheck" = "no"; then
    MAILDIR=""
elif test "$enable_mailcheck" = "yes"; then
    AC_MSG_CHECKING([location of mail directory])
    if test -n "$MAIL" ; then
        MAILDIR=`dirname "$MAIL"`
    else
	MAILDIR=""
	for dir in /var/mail /var/spool/mail /usr/spool/mail /usr/mail; do
	    if test -d $dir; then MAILDIR=$dir; break; fi
	done
    fi
    AC_MSG_RESULT([${MAILDIR:-(none)}])
else
    MAILDIR="$enable_mailcheck"
fi
if test -n "$MAILDIR"; then
    AC_DEFINE_UNQUOTED([MAILDIR], ["$MAILDIR"], [Directory of mail files.])
fi

dnl ### Names of the executable, library directory, and symlink.

if test "$enable_version" = "yes" && test "$program_suffix" = "NONE"; then
    program_suffix="-${TFVER}"
fi

EXENAME="tf"
test "${program_prefix}" != "NONE" && EXENAME="${program_prefix}${EXENAME}"
test "${program_suffix}" != "NONE" && EXENAME="${EXENAME}${program_suffix}"
if test "${program_transform_name}" != "NONE" && test -n "${program_transform_name}"; then
    EXENAME=`echo "${EXENAME}" | sed "${program_transform_name}"`
fi
LIBNAME="${EXENAME}-lib"

if test "$enable_symlink" = "no"; then
    SYMLINK=""
elif test "$enable_symlink" = "yes"; then
    SYMLINK='$(bindir)/tf'
else
    SYMLINK="$enable_symlink"
fi

AC_SUBST([EXENAME])
AC_SUBST([LIBNAME])
AC_SUBST([SYMLINK])

if test "$enable_inet6"   = "yes"; then AC_DEFINE([ENABLE_INET6], [1], [Define for IPv6 support.]) fi
if test "$enable_history" = "no"; then AC_DEFINE([NO_HISTORY], [1], [Define to disable history.]) fi
if test "$enable_process" = "no"; then AC_DEFINE([NO_PROCESS], [1], [Define to disable /quote and /repeat.]) fi
if test "$enable_float"   = "no"; then AC_DEFINE([NO_FLOAT], [1], [Define to disable floating point.]) fi

AC_CONFIG_FILES([Makefile src/Makefile src/tfdefs.h])
AC_OUTPUT

AC_MSG_NOTICE([
#####################################################
## executable: ${bindir}/${EXENAME}
## library:    ${datadir}/${LIBNAME}
## prefix:     ${prefix}
## SSL: ${enable_ssl}   MCCP: ${enable_mccp}   IPv6: ${enable_inet6}   termcap: ${enable_termcap:-yes}
##
## TinyFugue configuration successful.
## Use "make" to build, and "make install" to install.
])
