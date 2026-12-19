/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* Signals, crashes and shell commands.  The engine is a thread in a Qt
 * application: signals, job control and the terminal are the
 * application's, not tf's. */

#include "tfconfig.h"
#include <signal.h>
#include "port.h"
#include <sys/types.h>
#ifndef _WIN32
# include <sys/wait.h>
#endif
#include "tf.h"
#include "util.h"
#include "pattern.h"	/* for tfio.h */
#include "search.h"	/* for tfio.h */
#include "tfio.h"
#include "signals.h"
#include "attr.h"
#include "output.h"	/* oflush() */
#include "variable.h"
#include "tfqt.h"

#ifndef WIFEXITED
# define WIFEXITED(w)  (((w) & 0xFF) == 0)
#endif
#ifndef WEXITSTATUS
# define WEXITSTATUS(w)  (((w) >> 8) & 0xFF)
#endif

const int feature_core = 0;

void init_signals(void)
{
    /* A write to a closed pipe (/quote !) must not kill the program. */
#ifdef SIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
}

/* Nothing interrupts the engine yet: the loops that ask are where a GUI
 * "interrupt" would stop a runaway macro. */
int interrupted(void)
{
    return 0;
}

int suspend(void)
{
    oputs("% Suspending isn't available in QtFugue.");
    return 0;
}

/* Returns s, or a description of it if it is NULL or too long. */
const char *checkstring(const char *s)
{
    const char *p;

    if (!s) return "";
    for (p = s; *p; p++) {
	if (p - s > 255)
	    return "(invalid string: too long)";
    }
    return s;
}

void crash(int internal, const char *fmt, const char *file, int line, long n)
{
    fprintf(stderr, "> %s:  %s, line %d\n",
        internal ? "Internal error" : "Aborting", file, line);
    fputs("> ", stderr);
    fprintf(stderr, fmt, n);
    fputs("\n", stderr);
    abort();
}

int shell_status(int result)
{
    return (WIFEXITED(result)) ? WEXITSTATUS(result) : -1;
}

static attr_t shell_attrs;	/* colours last from line to line */

void tfq_shell_line(const char *line)
{
    String *str = decode_ansi(line, shell_attrs, EMUL_ANSI_ATTR, &shell_attrs);
    oputline(CS(str));
    oflush();		/* show it now, not when the command ends */
}

/* Run cmd, or open a terminal window if it is NULL. */
int shell(const char *cmd)
{
    int result;

    oflush();
    shell_attrs = 0;
    result = cmd ? tfq_shell(cmd) : tfq_terminal(getvar("SHELL"));
    if (*tfq_shell_error())
	eprintf("%s", tfq_shell_error());
    return result;
}
