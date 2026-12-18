/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/
static const char RCSid[] = "$Id: tty.c,v 35004.38 2007/01/13 23:12:39 kkeys Exp $";

/*
 * TTY driver routines.
 */

#include "tfconfig.h"

/* There is no terminal: the GUI draws everything (tfqt.h). */
#include "port.h"
#include "tf.h"
#include "util.h"
#include "tty.h"
#include "output.h"	/* columns, lines */
#include "socket.h"	/* transmit_window_size() */
#include "tfqt.h"

int no_tty = 1;		/* keeps tf out of visual mode */

void init_tty(void) {}
void cbreak_noecho_mode(void) {}
void reset_tty(void) {}

/* The GUI's window size, as a terminal's after SIGWINCH: main_loop() asks
 * each pass, and a change goes to the worlds that asked for it (NAWS). */
int get_window_size(void)
{
    int c = tfq_columns(), l = tfq_lines(), changed = 0;
    if (c > 0 && c != columns) { columns = c; changed = 1; }
    if (l > 0 && l != lines) { lines = l; changed = 1; }
    if (changed) transmit_window_size();
    return 1;
}

