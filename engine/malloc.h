/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* XMALLOC(), XCALLOC() and XREALLOC() never fail: if memory runs out, tf
 * frees a reserve and tries again, then exits.  MALLOC(), CALLOC() and
 * REALLOC() are the C library's, for code that handles failure itself.
 * FREE() frees either.  The x functions take the caller's file and line,
 * for code that passes on its own caller's.
 */

#ifndef MALLOC_H
#define MALLOC_H

#include <stddef.h>

extern int low_memory_warning;

#define XMALLOC(size)       xmalloc((size), __FILE__, __LINE__)
#define XCALLOC(size)       xcalloc((size), __FILE__, __LINE__)
#define XREALLOC(ptr, size) xrealloc((ptr), (size), __FILE__, __LINE__)
#define MALLOC(size)        malloc(size)
#define CALLOC(size)        calloc(1, (size))
#define REALLOC(ptr, size)  realloc((void*)(ptr), (size))
#define FREE(ptr)           xfree((void*)(ptr), __FILE__, __LINE__)

extern void *xmalloc(size_t size, const char *file, int line);
extern void *xcalloc(size_t size, const char *file, int line);
extern void *xrealloc(void *ptr, size_t size, const char *file, int line);
extern void  xfree(void *ptr, const char *file, int line);
extern void  init_malloc(void);

/* Fast allocation from pool.
 * Should be used only on objects which are freed frequently.
 */
#define palloc(item, type, pool, next, file, line) \
    ((pool) ? \
      ((item) = (pool), (pool) = (void*)(pool)->next) : \
      ((item) = (type *)xmalloc(sizeof(type), file, line)))

# define pfree_fl(item, pool, next, file, line) \
    ((item)->next = (void*)(pool), (pool) = (item))
# define pfreepool(type, pool, next) \
    do { \
	type *tmp; \
	while (pool) { \
	   tmp = pool; \
	   pool = (type*)pool->next; \
	   FREE(tmp); \
	} \
    } while (0)

#define pfree(item, pool, next)  pfree_fl(item, pool, next, __FILE__, __LINE__)


#endif /* MALLOC_H */
