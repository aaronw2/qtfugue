/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *  SPDX-License-Identifier: GPL-3.0-or-later
 ************************************************************************/

/* The engine's build settings, fixed per platform (CMake defines HAVE_ZLIB_H
 * and HAVE_LIBZ when it finds zlib). */

#ifndef TFCONFIG_H
#define TFCONFIG_H

#if !defined(_WIN32)
# define PLATFORM_UNIX 1
#endif

#if defined(_WIN32)
# define HAVE_UNISTD_H		0
# define HAVE_SYS_WAIT_H	0
# define HAVE_SYS_SELECT_H	0
# define HAVE_PWD_H		0
# define HAVE_GETPWNAM		0
# define HAVE_GETTIMEOFDAY	0	/* port.h supplies one */
# define HAVE_SIGACTION		0
# define HAVE_WAITPID		0
# define HAVE_SRANDOM		0
# define HAVE_STRCASECMP	0
# define HAVE_STRICMP		1
# define HAVE_STRCMPI		0
#else
# define HAVE_UNISTD_H		1
# define HAVE_SYS_WAIT_H	1
# define HAVE_SYS_SELECT_H	1
# define HAVE_PWD_H		1
# define HAVE_GETPWNAM		1
# define HAVE_GETTIMEOFDAY	1
# define HAVE_SIGACTION		1
# define HAVE_WAITPID		1
# define HAVE_SRANDOM		1
# define HAVE_STRCASECMP	1
# define HAVE_STRICMP		0
# define HAVE_STRCMPI		0
#endif

/* MCCP compression, with zlib */
#if defined(HAVE_ZLIB_H) && defined(HAVE_LIBZ) && HAVE_ZLIB_H && HAVE_LIBZ
# define HAVE_MCCP 1
#else
# define HAVE_MCCP 0
#endif

#if defined(_MSC_VER)
# define inline __inline
#endif

#include "tfdefs.h"

#ifndef NDEBUG
# define NDEBUG 1
#endif
#include <assert.h>

#endif /* TFCONFIG_H */
