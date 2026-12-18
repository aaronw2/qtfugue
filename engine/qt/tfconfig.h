/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *  SPDX-License-Identifier: GPL-3.0-or-later
 ************************************************************************/

/* tfconfig.h for the Qt build.
 *
 * The terminal build gets this file from configure.  The Qt build is
 * configured by CMake on Linux, macOS and Windows, so the answers are fixed
 * here per platform.  Networking, name lookup and SSL are done by Qt
 * (tfqt.h), and there is no terminal, so most of configure's questions don't
 * arise.  CMake defines HAVE_ZLIB_H/HAVE_LIBZ when it finds zlib.
 */

#ifndef TFCONFIG_H
#define TFCONFIG_H

#define TF_QT 1

#if defined(_WIN32)
# define PLATFORM_WIN32 1	/* not tf's old Cygwin/OS2 ports */
#else
# define PLATFORM_UNIX 1
#endif

#define MAILDIR		"/var/spool/mail"
#define RETSIGTYPE	void

#define STDC_HEADERS	1
#define HAVE_MEMORY_H	0
#define HAVE_LOCALE_H	1
#define HAVE_SETLOCALE	1
#define HAVE_STRCHR	1
#define HAVE_STRCSPN	1
#define HAVE_STRERROR	1
#define HAVE_STRFTIME	1
#define HAVE_STRTOD	1
#define HAVE_MEMCPY	1
#define HAVE_MEMSET	1
#define HAVE_RAISE	1
#define HAVE_SRAND	1
#define HAVE_TZSET	1
#define HAVE_FILENO	1
#define HAVE_GETCWD	1

#if defined(_WIN32)
# define HAVE_UNISTD_H		0
# define HAVE_SYS_WAIT_H	0
# define HAVE_SYS_SELECT_H	0
# define HAVE_PWD_H		0
# define HAVE_GETPWNAM		0
# define HAVE_GETTIMEOFDAY	0	/* port.h supplies one */
# define HAVE_KILL		0
# define HAVE_SIGACTION		0
# define HAVE_SETRLIMIT		0
# define HAVE_WAITPID		0
# define HAVE_SRANDOM		0
# define HAVE_STRCASECMP	0
# define HAVE_STRICMP		1
# define HAVE_STRCMPI		0
# define HAVE_GETWD		0
# define HAVE_INDEX		0
# define HAVE_BCOPY		0
# define HAVE_BZERO		0
#else
# define HAVE_UNISTD_H		1
# define HAVE_SYS_WAIT_H	1
# define HAVE_SYS_SELECT_H	1
# define HAVE_PWD_H		1
# define HAVE_GETPWNAM		1
# define HAVE_GETTIMEOFDAY	1
# define HAVE_KILL		1
# define HAVE_SIGACTION		1
# define HAVE_SETRLIMIT		1
# define HAVE_WAITPID		1
# define HAVE_SRANDOM		1
# define HAVE_STRCASECMP	1
# define HAVE_STRICMP		0
# define HAVE_STRCMPI		0
# define HAVE_GETWD		0
# define HAVE_INDEX		0
# define HAVE_BCOPY		0
# define HAVE_BZERO		0
#endif

/* networking is Qt's (tfqt.h) */
#define HAVE_SSL		0
#define SOCKS			0
#define ENABLE_INET6		1
#define HAVE_GETADDRINFO	1
#define HAVE_GAI_STRERROR	1
#define HAVE_CONNECT		1
#define HAVE_GETHOSTBYNAME	0
#define HAVE_GETHOSTNAME	0
#define HAVE_GETIPNODEBYNAME	0
#define HAVE_H_ERRNO		0
#define HAVE_HSTRERROR		0
#define HAVE_INET_ATON		0
#define HAVE_INET_PTON		0
#define HAVE_SOCKADDR_SA_LEN	0

/* no terminal */
#define TERMCAP			0
#define HARDCODE		1
#define HAVE_TERMIOS_H		0
#define HAVE_TERMIO_H		0
#define HAVE_SGTTY_H		0
#define NEED_PTEM_H		0

#ifndef HAVE_ZLIB_H
# define HAVE_ZLIB_H		0
#endif
#ifndef HAVE_LIBZ
# define HAVE_LIBZ		0
#endif
#define HAVE_MCCP (HAVE_ZLIB_H && HAVE_LIBZ)

#define SIZEOF_SHORT		2
#define SIZEOF_INT		4
#if defined(_WIN32)
# define SIZEOF_LONG		4	/* LLP64 */
#else
# define SIZEOF_LONG		(__SIZEOF_LONG__)
#endif

#define DISABLE_CORE		1
#define NO_HISTORY		0
#define NO_PROCESS		0
#define NO_FLOAT		0
#define NCOLORS			256

#if defined(_MSC_VER)
# define inline __inline
#endif

#ifndef PCRE2_CODE_UNIT_WIDTH
# define PCRE2_CODE_UNIT_WIDTH 8
#endif

#include "tfdefs.h"

#ifndef NDEBUG
# define NDEBUG 1
#endif
#include <assert.h>

#endif /* TFCONFIG_H */
