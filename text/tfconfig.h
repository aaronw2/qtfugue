/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* The terminal program's build settings; CMake defines HAVE_SSL, HAVE_MCCP,
 * DEFAULT_TFLIBD and UNAME.  (engine/qt/tfconfig.h is the Qt program's.) */

#ifndef TFCONFIG_H
#define TFCONFIG_H

#define TF_QT 0	/* the terminal program, not the Qt one */

/* GNU and POSIX extensions, before any system header */
#ifndef _GNU_SOURCE
# define _GNU_SOURCE 1
#endif
#define _DARWIN_C_SOURCE 1
#define _NETBSD_SOURCE 1
#define __EXTENSIONS__ 1

#ifndef HAVE_SSL
# define HAVE_SSL 0
#endif
#ifndef HAVE_MCCP
# define HAVE_MCCP 0
#endif
#ifndef ENABLE_INET6
# define ENABLE_INET6 1
#endif
#ifndef DISABLE_CORE
# define DISABLE_CORE 1
#endif

#ifndef NDEBUG
# define NDEBUG 1
#endif
#include <assert.h>

#endif /* TFCONFIG_H */
