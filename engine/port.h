/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

#ifndef PORT_H
#define PORT_H

/* The C library, POSIX's where there is one, and Windows' names for it. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#if defined(__GNUC__) || defined(__clang__)
# define NORET	__attribute__((noreturn))
#elif defined(_MSC_VER)
# define NORET	/* MSVC puts __declspec(noreturn) first; not worth it */
#else
# define NORET
#endif

/* tf's own printf (vSprintf) has conversions the compiler doesn't know */
#define format_printf(fmt, var)	/* empty */

#ifdef _WIN32
# include <io.h>
# include <direct.h>	/* chdir, getcwd */
# include <sys/stat.h>
# define popen		_popen
# define pclose		_pclose
# ifndef S_IRUSR
#  define S_IRUSR	_S_IREAD
#  define S_IWUSR	_S_IWRITE
#  define S_IXUSR	0
# endif
# ifndef S_IFDIR
#  define S_IFDIR	_S_IFDIR
# endif
# ifndef STDIN_FILENO
#  define STDIN_FILENO	0
#  define STDOUT_FILENO	1
#  define STDERR_FILENO	2
# endif
# define cstrcmp	_stricmp
# define cstrncmp	_strnicmp
#else
# include <unistd.h>
# include <strings.h>	/* strcasecmp */
# define cstrcmp	strcasecmp
# define cstrncmp	strncasecmp
#endif

#include <ctype.h>
#define lcase(x)  tolower((unsigned char)(x))
#define ucase(x)  toupper((unsigned char)(x))

/* The standard ctype functions expect an int argument, containing either EOF
 * or an unsigned char representation of a character.  The functions below do
 * not allow EOF, but do work on plain char values.  (The signedness becomes
 * important when using character sets other than 7-bit ASCII.)
 */
#define is_alnum(c)	isalnum((unsigned char)(c))
#define is_alpha(c)	isalpha((unsigned char)(c))
#define is_cntrl(c)	iscntrl((unsigned char)(c))
#define is_digit(c)	isdigit((unsigned char)(c))
#define is_graph(c)	isgraph((unsigned char)(c))
#define is_lower(c)	islower((unsigned char)(c))
#define is_print(c)	isprint((unsigned char)(c))
#define is_punct(c)	ispunct((unsigned char)(c))
#define is_space(c)	isspace((unsigned char)(c))
#define is_upper(c)	isupper((unsigned char)(c))
#define is_xdigit(c)	isxdigit((unsigned char)(c))

/* RRAND(lo,hi) returns a random integer in the range [lo,hi], hi >= lo.
 * RAND() returns a random integer in the range [0,RAND_MAX].
 * SRAND() seeds the generator.
 * random() is better than rand(), where it exists (not on Windows).
 */

#ifndef _WIN32
# define RAND()         (long)random()
# define SRAND(seed)    srandom(seed)
#else
# define RAND()         (long)rand()
# define SRAND(seed)    srand(seed)
#endif
#define RRAND(lo,hi)    tf_rrand((lo), (hi))

/* The range is computed in unsigned long, so it can't overflow even when
 * it spans most of long's range (the old macro did hi-lo+1 in long).  A
 * range wider than what RAND() returns is spread over by combining calls. */
static inline long tf_rrand(long lo, long hi)
{
    unsigned long range = (unsigned long)hi - (unsigned long)lo;
    unsigned long r = (unsigned long)RAND();
    if (range > (unsigned long)RAND_MAX)
	r = r * ((unsigned long)RAND_MAX + 1) + (unsigned long)RAND();
    return (long)((unsigned long)lo +
	(range == (unsigned long)-1 ? r : r % (range + 1)));
}


#ifndef PATH_MAX
# ifdef _MAX_PATH
#  define PATH_MAX _MAX_PATH	/* Windows */
# else
#  define PATH_MAX 4096
# endif
#endif


#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#endif /* PORT_H */
