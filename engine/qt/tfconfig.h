/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *  SPDX-License-Identifier: GPL-3.0-or-later
 ************************************************************************/

/* The engine's build settings, fixed per platform (CMake defines HAVE_ZLIB_H
 * and HAVE_LIBZ when it finds zlib). */

#ifndef TFCONFIG_H
#define TFCONFIG_H

#define TF_QT 1	/* the Qt program, not the terminal one */

/* The engine is written for POSIX (Linux, macOS, the BSDs) and Windows; where
 * Windows differs, the code tests _WIN32. */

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
