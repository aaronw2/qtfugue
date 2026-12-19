/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/
/*
 * TTY driver routines.
 */

#include "tfconfig.h"
#include "port.h"

#include <termios.h>
#include <sys/ioctl.h>                 /* TIOCGWINSZ */
#include <sys/select.h>

static struct termios old_tty;
static int is_custom_tty = 0;        /* is tty in customized mode? */

int no_tty = 1;

#include "tf.h"
#include "util.h"	/* for macro.h */
#include "search.h"	/* for variable.h */
#include "tty.h"
#include "output.h"	/* ch_visual() */
#include "macro.h"	/* add_ibind() */
#include "variable.h"	/* set_var_by_*() */

#define DEFAULT_COLUMNS 80

void init_tty(void)
{
    char bs[2], dline[2], bword[2], refresh[2], lnext[2];
    bs[0] = dline[0] = bword[0] = refresh[0] = lnext[0] = '\0';

    no_tty = !isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO);
    cbreak_noecho_mode();

    if (!no_tty) {

        *bs = old_tty.c_cc[VERASE];
        *dline = old_tty.c_cc[VKILL];
# ifdef VWERASE /* Not POSIX, but many systems have it. */
        *bword = old_tty.c_cc[VWERASE];
# endif
# ifdef VREPRINT /* Not POSIX, but many systems have it. */
        *refresh = old_tty.c_cc[VREPRINT];
# endif
# ifdef VLNEXT /* Not POSIX, but many systems have it. */
        *lnext = old_tty.c_cc[VLNEXT];
# endif
    }

    bs[1] = dline[1] = bword[1] = refresh[1] = lnext[1] = '\0';
    /* Note that some systems use \0 to disable, others use \377; we must
     * check both.  Also, some seem to leave garbage in some of the fields,
     * so we'll ignore anything that isn't a control character.
     */
    if (is_cntrl(*bs)      && *bs       && *bs != '\b' && *bs != '\177')
                                       add_ibind(bs,      "/DOKEY BSPC");
    if (is_cntrl(*bword)   && *bword)   add_ibind(bword,   "/DOKEY BWORD");
/*  if (is_cntrl(*dline)   && *dline)   add_ibind(dline,   "/DOKEY DLINE"); */
    if (is_cntrl(*refresh) && *refresh) add_ibind(refresh, "/DOKEY REFRESH");
    if (is_cntrl(*lnext)   && *lnext)   add_ibind(lnext,   "/DOKEY LNEXT");
}

int get_window_size(void)
{
    int ocol = columns, oline = lines;
    int new_wrapsize;
    struct winsize size;
    int first = 1;
retry:
    if (ioctl(STDIN_FILENO, TIOCGWINSZ, &size) < 0) return 0;
    if (size.ws_col > 0) columns = size.ws_col;
    if (size.ws_row > 0) lines = size.ws_row;

    if (first && lines < 3) {
	/* Konsole sometimes sends an incorrect resize followed by a correct
	 * resize.  The incorrect one would make tf disable visual mode.  So
	 * if the resize looks fishy, wait briefly for a second resize, and
	 * if we get it, ignore the first. */
	struct timeval timeout = {0,10000};
	first = 0;
	select(0, NULL, NULL, NULL, &timeout);
	goto retry;
    }

    if (columns == ocol && lines == oline) return 1;
    new_wrapsize = columns - (ocol - wrapsize);
    if (new_wrapsize < 1)
	new_wrapsize = columns > 1 ? columns - 1 : 1;
    /* set_int_var_direct avoids ch_wrap() */
    set_int_var_direct(&special_var[VAR_wrapsize], TYPE_INT, new_wrapsize);
    ch_visual(NULL);
    do_hook(H_RESIZE, NULL, "%d %d", columns, lines);
    return 1;
}

void cbreak_noecho_mode(void)
{
    struct termios tty;

    if (no_tty) return;
    if (tcgetattr(STDIN_FILENO, &tty) < 0) die("tcgetattr", errno);
    old_tty = tty;

    tty.c_lflag &= ~(ECHO | ICANON);
    tty.c_lflag |= ISIG;
    tty.c_iflag |= IGNBRK | IGNPAR;
    tty.c_iflag &= ~(ICRNL | INLCR | ISTRIP | IGNCR);
    tty.c_oflag &= ~OCRNL;
    /* Leave ONLCR on, so write(1) and other things that blast onto the screen
     * without asking look at least somewhat sane.
     */
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;
    tty.c_cc[VSTOP] = 0;	/* disable useless key */
    tty.c_cc[VSTART] = 0;	/* disable useless key */
#ifdef VDSUSP
    tty.c_cc[VDSUSP] = 0;	/* disable this useless and confusing key */
#endif

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &tty) < 0) die("tcsetattr", errno);
    is_custom_tty = 1;
}

void reset_tty(void)
{
    if (is_custom_tty) {
        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_tty) < 0)
	    perror("tcsetattr");
        else is_custom_tty = 0;
    }
}
