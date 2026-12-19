/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/
/* $Id: tf.h,v 35004.59 2007/01/13 23:12:39 kkeys Exp $ */

#ifndef TF_H
#define TF_H

#include "attrbits.h"	/* attr_t, cattr_t and their bits */

/* headers needed everywhere */
#include <time.h>
#include <sys/time.h>	/* for struct timeval */
#include "malloc.h"
#include "dstring.h"
#include "globals.h"


/*
 * TinyFugue global types and variables.
 */

typedef struct Program Program;
typedef struct Screen Screen;
typedef struct Pattern Pattern;
typedef struct Macro Macro;
typedef struct World World;

#define RESTRICT_SHELL  1
#define RESTRICT_FILE   2
#define RESTRICT_WORLD  3

typedef char smallstr[65];     /* Short buffer */

extern attr_t adj_attr(attr_t base, attr_t adj);


/* Macros for defining and manipulating bit vectors of arbitrary length.
 * VEC_TYPEDEF(type, size) holds bits 0 through size-1.
 */

#define LONGBITS  (sizeof(unsigned long) * CHAR_BIT)   /* bits per long */

#define VEC_TYPEDEF(type, size) \
    typedef struct { \
        unsigned long bits[(((size) + LONGBITS - 1) / LONGBITS)]; \
    } type

#define VEC_BIT(n)     (1UL << ((n) % LONGBITS))
#define VEC_SET(n,p)   ((p)->bits[(n)/LONGBITS] |= VEC_BIT(n))
#define VEC_CLR(n,p)   ((p)->bits[(n)/LONGBITS] &= ~VEC_BIT(n))
#define VEC_ISSET(n,p) (((p)->bits[(n)/LONGBITS] & VEC_BIT(n)) != 0)
#define VEC_ZERO(p)    memset((p)->bits, '\0', sizeof(*(p)))


/* Define enumerated constants */
#define ENUMEXTERN extern
#define bicode(a, b)  a 
#include "enumlist.h"

extern conString enum_off[];
extern conString enum_flag[];
extern conString enum_sub[];
extern conString enum_color[];

/* hook definitions */

extern int do_hook(int indx, const char *fmt, const char *argfmt, ...)
    format_printf(2, 4);

enum Hooks {
#define gencode(id, type)  H_##id 
#include "hooklist.h"
#undef gencode
    NUM_HOOKS
};

VEC_TYPEDEF(hookvec_t, NUM_HOOKS);


/* externs */
extern const char version[], sysname[], copyright[], contrib[], mods[];
extern int restriction, debug;
extern void internal_error(const char *file, int line,
    const char *fmt, ...) format_printf(3, 4);
extern void internal_error2(const char *file, int line, const char *file2,
    int line2, const char *fmt, ...) format_printf(5, 6);


#endif /* TF_H */
