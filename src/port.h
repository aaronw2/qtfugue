/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/
/* $Id: port.h,v 35004.38 2007/01/13 23:12:39 kkeys Exp $ */

#ifndef PORT_H
#define PORT_H

/* TF needs a POSIX.1-2008 system and a C99 compiler. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>		/* strcasecmp() */
#include <unistd.h>
#include <limits.h>
#include <ctype.h>

#if defined(__GNUC__) || defined(__clang__)
# define NORET  __attribute__ ((noreturn))
#else
# define NORET
#endif

/* tf's printf-like functions have conversions of their own (%S, %q, %b, %A),
 * so the compiler can't check their formats. */
#define format_printf(fmt, var)     /* empty */

#define cstrcmp(s, t)		strcasecmp((s), (t))
#define cstrncmp(s, t, n)	strncasecmp((s), (t), (n))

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

/* RRAND(lo,hi) returns a random integer in the range [lo,hi].
 * RAND() returns a random integer in the range [0,TF_RAND_MAX].
 * SRAND() seeds the generator.
 * Warning: RRAND() is undefined if hi < lo.
 */
#define RAND()         (int)random()
#define SRAND(seed)    srandom(seed)
#define RRAND(lo,hi)   tf_rrand((lo), (hi))
static inline long tf_rrand(long lo, long hi)
{
    unsigned long range = (unsigned long)hi - (unsigned long)lo;
    unsigned long r = (unsigned long)random();
    return (long)((unsigned long)lo + (range == ULONG_MAX ? r : r % (range + 1)));
}

#ifndef PATH_MAX
# define PATH_MAX 4096
#endif

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#endif /* PORT_H */
