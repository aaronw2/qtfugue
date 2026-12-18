/* tfdefs.h for the Qt build (see tfconfig.h).
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TFDEFS_H
#define TFDEFS_H

#if defined(_WIN32)
# define UNAME "Windows"
#elif defined(__APPLE__)
# define UNAME "macOS"
#else
# define UNAME "Linux"
#endif

#define stringify_token(s) #s
#define stringify_value(s) stringify_token(s)

/* The library directory is given at startup (tf_main's -L option), next to
 * the executable or in the app bundle; this is only a last resort. */
#define DEFAULT_TFLIBD "tf-lib"

#endif /* TFDEFS_H */
