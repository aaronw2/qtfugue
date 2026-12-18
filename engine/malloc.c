/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

#include "tfconfig.h"
#include "port.h"
#include "signals.h"
#include "malloc.h"

int low_memory_warning = 0;
static char *reserve = NULL;

void init_malloc(void)
{
    reserve = MALLOC(1024*16);
}

void *xmalloc(size_t size, const char *file, int line)
{
    void *memory;

    if (size == 0)
        core("xmalloc(%ld).", file, line, (long)size);

    if (!(memory = malloc(size))) {
        if (reserve) {
            low_memory_warning = 1;
            free(reserve);
            reserve = NULL;
            memory = malloc(size);
        }
        if (!memory)
            error_exit("xmalloc(%ld): out of memory.", file, line, (long)size);
    }
    return memory;
}

void *xrealloc(void *ptr, size_t size, const char *file, int line)
{
    void *memory;

    if (size == 0)
        core("xrealloc(%ld).", file, line, (long)size);

    if (!(memory = realloc(ptr, size))) {
        if (reserve) {
            low_memory_warning = 1;
            free(reserve);
            reserve = NULL;
            memory = realloc(ptr, size);
        }
        if (!memory)
            error_exit("xrealloc(%ld): out of memory.", file, line, (long)size);
    }
    return memory;
}

void *xcalloc(size_t size, const char *file, int line)
{
    return memset(xmalloc(size, file, line), '\0', size);
}

void xfree(void *ptr, const char *file, int line)
{
    (void)file; (void)line;
    free(ptr);
    if (!reserve)
        init_malloc();
}
