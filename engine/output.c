/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/


/*****************************************************************
 * Fugue output handling
 *
 * Written by Ken Keys (Hawkeye).
 * What the window does with tf's output: the GUI draws the lines and the
 * status line itself (tfqt.h).  text/output.c is the terminal's.
 *****************************************************************/

#include "tfconfig.h"
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "socket.h"	/* fgprompt(), fgname() */
#include "output.h"
#include "attr.h"
#include "macro.h"	/* add_ibind(), rebind_key_macros() */
#include "variable.h"
#include "expand.h"	/* current_command */
#include "parse.h"	/* expr_value_safe() */
#include "keyboard.h"	/* keyboard_pos */
#include "cmdlist.h"
#include "screen.h"
#include "world.h"	/* find_world() */
#include "tfqt.h"


#define DEFAULT_LINES   24
#define DEFAULT_COLUMNS 80

static int ready = 0;               /* has init_output() run? */

void dobell(int n)
{
    if (beep && n > 0) tfq_bell();
}

int change_term(Var *var)
{
    return 1;	/* there is no terminal to change */
}

/* Initialize output data. */
void init_output(void)
{
    lines = tfq_lines();
    columns = tfq_columns();
    if (columns <= 0) columns = DEFAULT_COLUMNS;
    if (lines   <= 0) lines   = DEFAULT_LINES;
    set_var_by_id(VAR_wrapsize, columns - 1);

    init_status();

    ready = 1;
    redraw();
    output_disabled = 0;
}

/*******************
 * WINDOW HANDLING *
 *******************/

int winlines(void)
{
    return lines - 1;
}

int redraw_window(Screen *screen, int already_clear)
{
    if (screen->needs_refilter && !screen_refilter(screen))
	return 0;

    fit_screen(screen);
    return 1;
}

int redraw(void)
{
    alert_timeout = tvzero;
    return redraw_window(display_screen, 1);
}

/* There is no screen to draw on: a change marks the status line, and
 * tfq_flush_status() formats it once and hands it to the GUI. */
static int status_dirty = 1;

void update_status_field(Var *var, stat_id_t internal)
{
    if (var && var->statusattrs && !ch_attr(var))
	return; /* error */
    status_dirty = 1;
}

int display_status_line(void)
{
    status_dirty = 1;
    return 1;
}

void alert(conString *msg)
{
    if (msg->attrs & F_GAG && gag)
	return;
    alert_id++;
    msg->links++; /* some callers pass msg with links==0, so we ++ and free */
    tfputline(msg, tferr);
    conStringfree(msg);
}

void clear_alert(void)
{
    alert_timeout = tvzero;
    alert_id = 0;
}

/* used by %{visual}, %{isize}, SIGWINCH */
int ch_visual(Var *var)
{
    /* visual, isize and scroll are kept for old scripts: the GUI's layout
     * does not change with them. */
    return 1;
}

int ch_status_height(Var *var)
{
    if (status_height > max_status_height) {
	eprintf("%s must be <= %ld", var->val.name, (long)max_status_height);
	return 0;
    }
    status_dirty = 1;
    return 1;
}

/* the GUI has the keypad, not tf */
int tog_keypad(Var *var)
{
    return 1;
}

int ch_expnonvis(Var *var)
{
    return 1;
}

/* used by %{wrap}, %{wrappunct}, %{wrapsize}, %{wrapspace} */
int ch_wrap(Var *var)
{
    if (!ready)	/* e.g., called by init_variables() */
	return 1;

    redraw_window(display_screen, 0);
    transmit_window_size();
    return 1;
}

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

void fix_screen(void)
{
    oflush();
}

/* minimal_fix_screen() avoids use of possibly corrupted structures. */
void minimal_fix_screen(void)
{
    output_disabled++;
}

/* keyboard.c says how the input line changed.  The GUI draws its own. */
void iput(int len)
{
}

void inewline(void)
{
}

void idel(int place)
{
    if (place < keyboard_pos) keyboard_pos = place;
}

int igoto(int place)
{
    if (place < 0)
        place = 0;
    if (place > keybuf->len)
        place = keybuf->len;
    if (place == keyboard_pos)
	dobell(1);
    keyboard_pos = place;
    return keyboard_pos;
}

void do_refresh(void)
{
    need_refresh = 0;
}

void logical_refresh(void)
{
    oflush();
    need_refresh = 0;
}


void reset_outcount(Screen *screen)
{
    if (!screen) screen = display_screen;
    screen->outcount = lines - 1;
}

int clear_more(int new)
{
    int scrolled = 0;

    if (new < 0) return 0;	/* no scrolling back: the GUI has scrollback */
    if (!display_screen->paused) return 0;
    while (scrolled < new && nextbot(display_screen))
	scrolled++;
    while (display_screen->viewsize > winlines())
	nexttop(display_screen);
    if (scrolled < new) {
	display_screen->paused = 0;
	display_screen->outcount = new - scrolled;
    }
    update_status_field(NULL, STAT_MORE);
    return scrolled;
}

/****************
 * Main drivers *
 ****************/

/* Send one logical line (or a prompt; NULL clears it) to the GUI, with each
 * byte's effective attributes, the way hwrite() would draw them. */
void tfq_emit(const char *world, conString *line, int prompt)
{
    static attr_t *attrs = NULL;
    static int attrs_size = 0;
    attr_t base, a;
    int i, any = 0;

    if (!line) {
	tfq_prompt(world ? world : "", "", 0, NULL, 0);
	return;
    }
    base = line->attrs & F_HWRITE;
    if (!hilite) base = 0;
    if (line->charattrs && hilite) {
	if (attrs_size < line->len + 1) {
	    attrs_size = line->len + 64;
	    attrs = (attr_t *)XREALLOC(attrs, attrs_size * sizeof(attr_t));
	}
	for (i = 0; i < line->len; i++) {
	    a = adj_attr(base, line->charattrs[i]);
	    if (a & F_HILITE) a = (a & ~F_HILITE) | hiliteattr;
	    attrs[i] = a;
	    any |= (a != 0);
	}
    }
    if (base & F_HILITE) base = (base & ~F_HILITE) | hiliteattr;
    if (line->attrs & F_BELL) base |= F_BELL;
    if (prompt)
	tfq_prompt(world ? world : "", line->data, line->len,
	    any ? attrs : NULL, base);
    else
	tfq_line(world ? world : "", line->data, line->len,
	    any ? attrs : NULL, base);
}

/* Format the status line, if it changed or the width did, and send each of
 * its rows to the GUI, with attributes as hwrite() would draw them. */
void tfq_flush_status(void)
{
    static int last_columns = -1, last_height = -1;
    static attr_t *attrs = NULL;
    static int attrs_size = 0;
    int row, i, saved_columns;
    attr_t a;
    /* The status row is as wide as the window, wider than the output (no
     * scrollbar or margins): tf lays the line out at the row's width, so
     * the fields at its right end (the clock) end at the window's edge. */
    int width = tfq_status_columns();

    if (width <= 0) width = columns;
    if (width != last_columns || status_height != last_height)
	status_dirty = 1;
    if (!status_dirty)
	return;
    status_dirty = 0;
    last_columns = width;
    last_height = status_height;
    saved_columns = columns;
    columns = width;

    output_disabled++;
    format_status_line();
    output_disabled--;

    if (status_height == 0)
	tfq_status(-1, 0, "", 0, NULL);
    for (row = 0; row < status_height; row++) {
	conString *line = status_text(row, 0, columns);
	if (attrs_size < line->len) {
	    attrs_size = line->len + 64;
	    attrs = (attr_t *)XREALLOC(attrs, attrs_size * sizeof(attr_t));
	}
	for (i = 0; i < line->len; i++) {
	    a = (line->charattrs && hilite) ? line->charattrs[i] : 0;
	    if (a & F_HILITE) a = (a & ~F_HILITE) | hiliteattr;
	    attrs[i] = a;
	}
	tfq_status(row, status_height, line->data, line->len, attrs);
    }
    columns = saved_columns;
}

/* The world a screen belongs to, or "" for tf's own screen. */
static const char *screen_world(Screen *screen)
{
    World *w;
    if (screen == default_screen) return "";
    for (w = find_world(NULL); w; w = w->next)
	if (w->screen == screen) return w->name;
    return "";
}

void oflush(void)
{
    static int lastsize;
    int waspaused;
    Screen *screen = display_screen;

    if (output_disabled) return;

    if (!(waspaused = screen->paused)) {
        lastsize = 0;
        while (next_physline(screen))
	    ;
    }

    if (screen->paused) {
        if (!waspaused || moresize(screen) / morewait > lastsize / morewait)
            update_status_field(NULL, STAT_MORE);
        lastsize = moresize(screen);
    }
}

void show_line(Screen *screen, conString *line)
{
    tfq_emit(screen_world(screen), line, 0);
}

void screen_ended(void)
{
}
