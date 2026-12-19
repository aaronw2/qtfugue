/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* What output.c in engine/ (the window) and in text/ (the terminal) share:
 * screen.c and status.c.  The rest of tf uses output.h. */
#ifndef SCREEN_H
#define SCREEN_H

#define Wrap (wrapsize ? wrapsize : columns)
#define morewait 50
#define max_status_height 6

/* If var==NULL and internal<0, the status is a constant string */
typedef struct statusfield {
    char *name;
    stat_id_t internal;	/* index of internal status being watched */
    Var *var;		/* variable being watched */
    Var *fmtvar;	/* variable containing format expression */
    Var *attrvar;	/* variable containing attribute string */
    int width;
    int rightjust;
    int column;
    int row;
    attr_t attrs;	/* attibutes from status_fields */
    attr_t vattrs;	/* attibutes from status_attr_{int,var}_<name> */
} StatusField;

extern int output_disabled;		/* is it safe to oflush()? */

/* ---- screen.c ---- */
extern int  screen_filter(Screen *screen, conString *str);
extern int  nextbot(Screen *screen);
extern int  prevtop(Screen *screen);
extern int  nexttop(Screen *screen);
extern int  more_above(Screen *screen);
extern int  screen_refilter(Screen *screen);
extern void fit_screen(Screen *screen);
extern void clear_screen_view(Screen *screen);
extern int  next_physline(Screen *screen);

/* ---- status.c ---- */
extern String status_line[max_status_height][1];
extern List statusfield_list[max_status_height][1];
extern void init_status(void);
extern void fit_status_cells(void);
extern int  statusfield_column(StatusField *field);
extern int  format_statusfield(StatusField *field);
extern conString *status_text(int row, int start, int width);

/* ---- each program's output.c ---- */
extern void switch_screen(int quiet);
/* screen_end() has shown the end: /more's prompt goes */
extern void screen_ended(void);
#if TF_QT
extern void show_line(Screen *screen, conString *line);
#endif

#endif /* SCREEN_H */
