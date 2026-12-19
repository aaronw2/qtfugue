/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* The status line: its fields, and the text each one shows.  Both programs
 * use this; each draws the rows in its own output.c. */

#include "tfconfig.h"
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "socket.h"	/* fg_screen */
#include "utf8.h"
#include "output.h"
#include "attr.h"
#include "macro.h"	/* do_hook() */
#include "variable.h"
#include "expand.h"	/* current_command */
#include "parse.h"	/* expr_value_safe() */
#include "cmdlist.h"
#include "screen.h"

static Var bogusvar;   /* placeholder for StatusField->var */

#define true_status_pad (status_pad && *status_pad ? *status_pad : ' ')

/* formatted status lines, without alert */
String status_line[max_status_height][1] = {
    STATIC_BUFFER_INIT, STATIC_BUFFER_INIT, STATIC_BUFFER_INIT,
    STATIC_BUFFER_INIT, STATIC_BUFFER_INIT, STATIC_BUFFER_INIT };
List statusfield_list[max_status_height][1];
struct timeval clock_update ={0,0}; /* when clock needs to be updated */

static StatusField *variable_width_field[max_status_height];
static int status_left[max_status_height];  /* size of status line left part */
static int status_right[max_status_height]; /* size of status line right part */

/* Each byte of status_line[row] is one column.  With %utf8 on, a column
 * can hold a character of several bytes: then status_cp[row] holds its
 * code point, status_line[row] a placeholder, and the right half of a
 * wide character is STATUS_CONT.  0 means the byte itself. */
#define STATUS_CONT	(-2L)
static long *status_cp[max_status_height];
static int status_cp_cols = 0;

void init_status(void)
{
    int i;

    for (i = 0; i < max_status_height; i++) {
	init_list(statusfield_list[i]);
	Stringninit(status_line[i], columns);
	check_charattrs(status_line[i], columns, 0, __FILE__, __LINE__);
    }
    status_cp_cols = 0;
}

static const char *parse_statusfield(StatusField *field, const char *s)
{
    const char *t;

    memset(field, 0, sizeof(*field));
    field->internal = -1;

    if (is_quote(*s)) {                                /* string literal */
	STATIC_BUFFER(buffer);
	if (!stringliteral(buffer, &s)) {
	    eprintf("%S", buffer);
	    return NULL;
	}
	field->name = STRDUP(buffer->data);
    } else if (*s == '@') {                            /* internal */
	for (t = ++s; is_alnum(*s) || *s == '_'; s++);
	field->name = strncpy(XMALLOC(s - t + 1), t, s - t);
	field->name[s-t] = '\0';
	field->internal = enum2int(field->name, 0, enum_status,
	    "status_fields internal status");
	FREE(field->name);
	field->name = NULL;
	if (field->internal < 0)
	    return NULL;
    } else if (is_alnum(*s) || *s == '_') {            /* variable */
	for (t = s++; is_alnum(*s) || *s == '_'; s++);
	field->name = strncpy(XMALLOC(s - t + 1), t, s - t);
	field->name[s-t] = '\0';
	field->var = &bogusvar;
    } else {                                           /* blank */
	field->name = NULL;
    }

    if (*s == ':') {
	while (*++s == '-')
	    field->rightjust = !field->rightjust;
	field->width = strtoint(s, &s);
	/* no screen is wider, and the sum of all widths must fit an int */
	if (field->width > 9999) field->width = 9999;
	if (field->width < -9999) field->width = -9999;
    }

    if (*s == ':') {
	for (t = s + 1; *s && !is_space(*s); s++);
	if (!parse_attrs(t, &field->attrs, ' '))
	    return NULL;
    }

    if (*s && !is_space(*s)) {
	eprintf("garbage in status field: %.8s", s);
	return NULL;
    }
    return s;
}

static Var *status_var(const char *type, const char *suffix)
{
    STATIC_BUFFER(name);
    Stringcat(Stringcat(Stringcpy(name, "status_"), type), suffix);
    return findorcreateglobalvar(name->data);
}

conString *status_field_text(int row)
{
    ListEntry *node;
    StatusField *f;
    String *buf = Stringnew(NULL, columns, 0);
    int width;

    if (row < 0 || row >= max_status_height)
	return CS(buf);
    for (node = statusfield_list[row]->head; node; node = node->next) {
	if (node != statusfield_list[row]->head)
	    Stringadd(buf, ' ');
	f = (StatusField*)node->datum;
	width = f->width;
	if (f->internal >= 0) {
	    Stringadd(buf, '@');
	    SStringcat(buf, &enum_status[f->internal]);
	} else if (f->var) {
	    Stringcat(buf, f->var->val.name);
	} else if (f->name) {
	    Sappendf(buf, "\"%q\"", '"', f->name);
	    if (width == strlen(f->name)) width = 0;
	}
	if (!width && !f->attrs && !f->rightjust)
	    continue;
	Stringadd(buf, ':');
	if (width || f->rightjust)
	    Sappendf(buf, "%s%d", f->rightjust ? "-" : "", width);
	if (!f->attrs)
	    continue;
	Stringadd(buf, ':');
	attr2str(buf, f->attrs);
    }
    return CS(buf);
}

static void regen_status_fields(int row)
{
    ListEntry *node;
    StatusField *f;
    int column;

    /* finish calculations on status_fields_list */
    for (node = statusfield_list[row]->head; node; node = node->next) {
        f = (StatusField*)node->datum;
        if (f->var) { /* f->var == &bogusvar */
	    if (f->var == &bogusvar) {
		f->var = findorcreateglobalvar(f->name);
		FREE(f->name);
		f->name = NULL;
	    }
            f->var->statuses++;
	    f->fmtvar = status_var("var_", f->var->val.name);
	    f->attrvar = status_var("attr_var_", f->var->val.name);
	} else if (f->internal >= 0) {
	    f->fmtvar = status_var("int_", enum_status[f->internal].data);
	    f->attrvar = status_var("attr_int_", enum_status[f->internal].data);
	} else {
	    continue;
	}
	f->fmtvar->statusfmts++;
	f->attrvar->statusattrs++;
	if (ch_attr(f->attrvar))
	    f->vattrs = f->attrvar->val.u.attr;
    }

    clock_update.tv_sec = 0;
    variable_width_field[row] = NULL;
    status_left[row] = status_right[row] = 0;
    column = 0;
    for (node = statusfield_list[row]->head; node; node = node->next) {
        f = (StatusField*)node->datum;
        status_left[row] = f->column = column;
        if (f->width == 0) {
	    variable_width_field[row] = f;
	    break;
	}
        column += f->width;
    }
    column = 0;
    if (node) {
        for (node = statusfield_list[row]->tail; node; node = node->prev) {
            f = (StatusField*)node->datum;
            if (f->width == 0) break;
            status_right[row] = -(f->column = (column -= f->width));
        }
    }

    if (row == 0) {
	/* regenerate the value of %status_fields for backward compatibility */
	conString *buf = status_field_text(row);
	/* set_str_var_direct avoids error checking and recursion */
	set_str_var_direct(&special_var[VAR_stat_fields], TYPE_STR, buf);
    }

    update_status_line(NULL);
}

static ListEntry *find_statusfield_by_template(StatusField *target,
    int full_comparison, const char *label)
{
    ListEntry *node;
    StatusField *f;
    int row;

    for (row = 0; row < status_height; row++) {
	if (target->row >= 0 && row != target->row) continue;
	for (node = statusfield_list[row]->head; node; node = node->next) {
	    f = (StatusField*)node->datum;
	    if (target->internal >= 0) {
		if (target->internal != f->internal) continue;
	    } else if (target->var) {
		if (!f->var || strcmp(target->name, f->var->val.name) != 0)
		    continue;
	    } else if (target->name) {
		if (!f->name || cstrcmp(target->name, f->name) != 0)
		    continue;
	    }
	    if (full_comparison) {
		if (target->width && target->width != f->width) continue;
		if (target->attrs && target->attrs != f->attrs) continue;
	    }
	    return node;
	}
    }
    if (label) {
	eprintf(
	    target->row<0 ? "%s: no such field" : "%s: no such field in row %d",
	    label, target->row);
    }
    return NULL;
}

static ListEntry *find_statusfield_by_name(int row, const char *spec)
{
    ListEntry *result = NULL;
    StatusField target;
    if (parse_statusfield(&target, spec)) {
	target.row = row;
	result = find_statusfield_by_template(&target, TRUE, spec);
    }
    if (target.name) FREE(target.name);
    return result;
}

int ch_status_int(Var *var)
{
    if (warn_status)
	warnprintf("the default value of %s has "
	    "changed between tf version 4 and 5.", var->val.name);
    return 1;
}

static void free_statusfield(StatusField *field)
{
    if (field->var && field->var != &bogusvar && !--field->var->statuses)
	freevar(field->var);
    if (field->fmtvar && !--field->fmtvar->statuses)
	freevar(field->fmtvar);
    if (field->attrvar && !--field->attrvar->statuses)
	freevar(field->attrvar);
    if (field->name)
	FREE(field->name);
    FREE(field);
}

static int status_add(int reset, int nodup, int row, ListEntry *where,
    const char *s,
    long spacer) /* spacer>0 goes after new field, spacer<0 goes before */
{
    int totwidth = 0, vwf_found = 0;
    List newlist[1];
    StatusField *field;

    init_list(newlist);

    if (!reset) {
	vwf_found = !!variable_width_field[row];
	totwidth = status_left[row] + status_right[row];
    }

    /* validate and insert new fields */
    while (1) {
        while(is_space(*s)) s++;
        if (!*s) break;
        field = XMALLOC(sizeof(*field));
	if (!(s = parse_statusfield(field, s)))
            goto status_add_error;
	field->row = row;

        if (!field->width && !field->var && field->internal < 0 && field->name)
            field->width = strlen(field->name);

	if (nodup && find_statusfield_by_template(field, FALSE, NULL)) {
	    free_statusfield(field);
	    continue;
	}

        if (field->width != 0) {
            totwidth += field->width;
	} else {
	    if (vwf_found) {
		eprintf("Only one variable width status field is allowed.");
		goto status_add_error;
	    }
	    vwf_found = 1;
	}

	inlist(field, newlist, newlist->tail);
    }

    if (spacer && newlist->head && !reset && statusfield_list[row]->head) {
        field = XCALLOC(sizeof(*field));
        field->internal = -1;
	field->row = row;
	totwidth += (field->width = spacer < 0 ? -spacer : spacer);
	inlist(field, newlist, spacer >= 0 ? NULL : newlist->tail);
    }

    if (totwidth > columns) {
        warnprintf("total status width (%d) is wider than screen (%d)",
	    totwidth, columns);
    }

    if (reset) {
	/* delete old fields and clean up referents */
	while (statusfield_list[row]->head)
	    free_statusfield(unlist(statusfield_list[row]->head,
		statusfield_list[row]));
	*statusfield_list[row] = *newlist;
    } else {
	/* insert new fields into list */
	/* (We could be faster with ptr swapping, but this isn't critical) */
	while (newlist->head) {
	    field = (StatusField*)unlist(newlist->head, newlist);
	    where = inlist(field, statusfield_list[row], where);
	}
    }

    regen_status_fields(row);
    return 1;

status_add_error:
    free_statusfield(field);
    while (newlist->head)
	free_statusfield(unlist(newlist->head, newlist));
    return 0;
}

struct Value *handle_status_add_command(String *args, int offset)
{
    int opt, nodup = FALSE, row = -1, reset = 0;
    ValueUnion uval;
    long spacer = 1;
    const char *ptr, *before = NULL, *after = NULL;
    ListEntry *where;

    startopt(CS(args), "A:B:s#r#xc");
    while ((opt = nextopt(&ptr, &uval, NULL, &offset))) {
	switch (opt) {
	case 'A':  after = STRDUP(ptr);   before = NULL;  break;
	case 'B':  before = STRDUP(ptr);  after = NULL;   break;
	case 's':  spacer = uval.ival;  break;
	case 'r':  row = uval.ival;     break;
	case 'x':  nodup = TRUE;  break;
	case 'c':  reset = 1;     break;
        default:   return shareval(val_zero);
	}
    }

    if (after) {
	if (*after) {
	    where = find_statusfield_by_name(row, after);
	    if (!where) return shareval(val_zero);
	    row = ((StatusField*)(where->datum))->row;
	} else {
	    if (row < 0) row = 0;
	    where = statusfield_list[row]->tail;
	}
	FREE(after);
    } else if (before) {
	spacer = -spacer;
	if (*before) {
	    where = find_statusfield_by_name(row, before);
	    if (!where) return shareval(val_zero);
	    row = ((StatusField*)(where->datum))->row;
	    where = where->prev;
	} else {
	    if (row < 0) row = 0;
	    where = NULL;
	}
	FREE(before);
    } else {
	if (row < 0) row = 0;
	where = statusfield_list[row]->tail;
    }

    return shareval(
	status_add(reset, nodup, row, where, args->data + offset, spacer) ?
	val_one : val_zero);
}

int ch_status_fields(Var *var)
{
    if (warn_status) {
	warnprintf("setting status_fields directly is deprecated, "
	    "and may clobber useful new features introduced in version 5.  "
	    "The recommended way to change "
	    "status fields is with /status_add, /status_rm, or /status_edit. "
	    "(This warning can be disabled with \"/set warn_status=off\".)");
    }
    return status_add(TRUE, FALSE, 0, NULL,
	status_fields ? status_fields : "", 0);
}

static int getspacer(ListEntry *node)
{
    StatusField *f;
    if (!node) return 0;
    f = node->datum;
    return (f->var || f->internal >= 0 || f->name) ? 0 : f->width;
}

struct Value *handle_status_rm_command(String *args, int offset)
{
    ValueUnion uval;
    long row = -1;
    int opt;
    ListEntry *node;

    startopt(CS(args), "r#");
    while ((opt = nextopt(NULL, &uval, NULL, &offset))) {
	switch (opt) {
	case 'r':  row = uval.ival; break;
        default:   return shareval(val_zero);
	}
    }

    node = find_statusfield_by_name(row, args->data + offset);
    if (!node) return shareval(val_zero);
    row = ((StatusField*)(node->datum))->row;
    if (variable_width_field[row] == node->datum)
	variable_width_field[row] = NULL;
    if (!node->prev && getspacer(node->next)) {
	unlist(node->next, statusfield_list[row]); /* remove leading spacer */
    } else if (!node->next && getspacer(node->prev)) {
	unlist(node->prev, statusfield_list[row]); /* remove trailing spacer */
    } else if (getspacer(node->prev) && getspacer(node->next)) {
	/* remove smaller of two neighboring spacers */
	if (getspacer(node->prev) < getspacer(node->next))
	    unlist(node->prev, statusfield_list[row]);
	else
	    unlist(node->next, statusfield_list[row]);
    }
    unlist(node, statusfield_list[row]);
    regen_status_fields(row);
    return shareval(val_one);
}

struct Value *handle_status_edit_command(String *args, int offset)
{
    ValueUnion uval;
    long row = -1;
    int opt;
    StatusField *field;
    ListEntry *node;

    startopt(CS(args), "r#");
    while ((opt = nextopt(NULL, &uval, NULL, &offset))) {
	switch (opt) {
	case 'r':  row = uval.ival; break;
        default:   return shareval(val_zero);
	}
    }

    field = XMALLOC(sizeof(*field));
    if (!parse_statusfield(field, args->data + offset)) {
	free_statusfield(field);
	return shareval(val_zero);
    }
    field->row = row;
    node = find_statusfield_by_template(field, FALSE, args->data + offset);
    if (!node) {
	free_statusfield(field);
	return shareval(val_zero);
    }
    row = field->row = ((StatusField*)(node->datum))->row;
    if (!field->width && variable_width_field[row] &&
	node->datum != variable_width_field[row])
    {
	eprintf("Only one variable width status field per row is allowed.");
	free_statusfield(field);
	return shareval(val_zero);
    }
    free_statusfield(node->datum);
    node->datum = field;
    regen_status_fields(field->row);
    return shareval(val_one);
}

/* returns column of field, or -1 if field is obscured by alert */
int statusfield_column(StatusField *field)
{
    int column;
    if (field->column >= 0)
	return (field->column > columns) ? columns : field->column;
    column = field->column +
	((status_left[field->row] + status_right[field->row] > columns) ?
	status_left[field->row] + status_right[field->row] : columns);
    return (column > columns) ? columns : column;
}

static int status_width(StatusField *field, int start)
{
    int width;
    if (start >= columns) return 0;
    width = (field->width == 0) ?
	columns - status_right[field->row] - status_left[field->row] :
	(field->width > 0) ? field->width : -field->width;
    if (width > columns - start)
        width = columns - start;
    if (width < 0)
	width = 0;
    return width;
}

int handle_status_width_func(const char *name)
{
    /* XXX need to be able to specify row */
    ListEntry *node = find_statusfield_by_name(-1, name);
    StatusField *field = node ? (StatusField*)node->datum : NULL;
    return field ? status_width(field, statusfield_column(field)) : 0;
}

/* Every row of cells is as wide as the screen. */
void fit_status_cells(void)
{
    int row;

    if (status_cp_cols == columns) return;
    for (row = 0; row < max_status_height; row++) {
	status_cp[row] = XREALLOC(status_cp[row], columns * sizeof(long));
	memset(status_cp[row], 0, columns * sizeof(long));
	if (status_line[row]->len < columns)
	    Stringnadd(status_line[row], ' ', columns - status_line[row]->len);
	Stringtrunc(status_line[row], columns);
    }
    status_cp_cols = columns;
}

static void set_status_cell(int row, int x, char c, long cp, attr_t attr)
{
    if (x >= columns) return;
    fit_status_cells();
    status_line[row]->data[x] = c;
    status_line[row]->charattrs[x] = attr;
    status_cp[row][x] = cp;
}

/* Draw width columns of status row row, starting at column start. */
/* The text of some columns of a row, with an attribute for each byte.  It is
 * valid until the next call. */
conString *status_text(int row, int start, int width)
{
    STATIC_BUFFER(buf);
    int x, oldlen, n;
    char u[4];

    fit_status_cells();
    Stringtrunc(buf, 0);
    check_charattrs(buf, 0, 0, __FILE__, __LINE__);
    for (x = start; x < start + width && x < columns; x++) {
	long cp = status_cp[row][x];
	oldlen = buf->len;
	if (utf8mode && cp == STATUS_CONT) {
	    if (x == start) Stringadd(buf, ' ');	/* half a character */
	    else continue;
	} else if (utf8mode && cp > 0) {
	    if (x + 1 < columns && status_cp[row][x+1] == STATUS_CONT &&
		x + 1 >= start + width)
		Stringadd(buf, ' ');	/* only half of it is drawn */
	    else if ((n = u8_encode(cp, u)) > 0)
		Stringfncat(buf, u, n);
	    else
		Stringadd(buf, '?');
	} else {
	    Stringadd(buf, status_line[row]->data[x]);
	}
	for (n = oldlen; n < buf->len; n++)
	    buf->charattrs[n] = status_line[row]->charattrs[x];
    }
    buf->attrs = status_line[row]->attrs;
    return CS(buf);
}

int format_statusfield(StatusField *field)
{
    STATIC_BUFFER(scratch);
    const char *old_command;
    Value *fmtval, *val = NULL;
    Program *prog;
    int width, vwidth, x, i, n;

    output_disabled++;
    Stringtrunc(scratch, 0);
    if (field->internal >= 0 || field->var) {
        fmtval = getvarval(field->fmtvar);
        old_command = current_command;
        if (fmtval) {
            current_command = fmtval->name;
	    if (fmtval->type & TYPE_EXPR) {
		prog = fmtval->u.prog;
	    } else if (fmtval->type == TYPE_STR) {
		prog = compile_tf(valstr(fmtval), 0, -1, 1, 2);
		if ((fmtval->u.prog = prog))
		    fmtval->type |= TYPE_EXPR;
	    } else {
		prog = compile_tf(valstr(fmtval), 0, -1, 1, 0);
	    }
	    if (prog) {
		/* a trigger may have set the format */
		from_server++;
		val = expr_value_safe(prog);
		from_server--;
		if (!(fmtval->type & TYPE_EXPR))
		    prog_free(prog);
	    }
	    if (val) {
		SStringcpy(scratch, valstr(val));
		freeval(val);
	    } else {
		SStringcpy(scratch, blankline);
	    }
        } else if (field->var) {
            current_command = field->var->val.name;
            val = getvarval(field->var);
            SStringcpy(scratch, val ? valstr(val) : blankline);
        }
        current_command = old_command;
    } else if (field->name) {   /* string literal */
        Stringcpy(scratch, field->name);
    }

    x = statusfield_column(field);
    width = status_width(field, x);
    if (utf8mode) {
        Stringtrunc(scratch, u8_fit(scratch->data, scratch->len, width, &vwidth));
    } else {
        if (scratch->len > width)
            Stringtrunc(scratch, width);
        vwidth = scratch->len;
    }

    if (field->rightjust && vwidth < width) {          /* left pad */
	for (i = 0; i < width - vwidth; i++, x++)
	    set_status_cell(field->row, x, true_status_pad, 0, status_attr);
    }

    if (scratch->len) {                                      /* value */
        attr_t attrs = scratch->attrs;
        attrs = adj_attr(attrs, status_attr);
        attrs = adj_attr(attrs, field->attrs);
        attrs = adj_attr(attrs, field->vattrs);
	for (i = 0; i < scratch->len; i += n) {
	    attr_t a = scratch->charattrs ?
		adj_attr(attrs, scratch->charattrs[i]) : attrs;
	    long cp;
	    int w;
	    n = 1;
	    if (!utf8mode || !(scratch->data[i] & 0x80)) {
		set_status_cell(field->row, x++, scratch->data[i], 0, a);
		continue;
	    }
	    n = u8_decode(scratch->data + i, scratch->len - i, &cp);
	    if (cp < 0 && scratch->data[i] == (char)0x80) {
		/* tf's stand-in for NUL: hwrite() shows it as ^@ */
		set_status_cell(field->row, x++, scratch->data[i], 0, a);
		continue;
	    }
#if TF_QT
	    /* not UTF-8: a Latin-1 letter, as the window shows such text */
	    if (cp < 0 && (unsigned char)scratch->data[i] >= 0xA0)
		cp = (unsigned char)scratch->data[i];
#endif
	    w = cp < 0 ? -1 : u8_cpwidth(cp);
	    if (w < 0) {
		cp = 0xFFFD;
		w = 1;
	    }
	    if (w == 0)
		continue;	/* a combining mark has no column of its own */
	    set_status_cell(field->row, x++, '?', cp, a);
	    if (w == 2)
		set_status_cell(field->row, x++, ' ', STATUS_CONT, a);
	}
    }

    if (!field->rightjust && vwidth < width) {         /* right pad */
	for (i = 0; i < width - vwidth; i++, x++)
	    set_status_cell(field->row, x, true_status_pad, 0, status_attr);
    }

    if (field->internal == STAT_MORE)
        need_more_refresh = 0;
    if (field->internal == STAT_CLOCK) {
        struct tm *local;
	time_t sec = time(NULL);
        /* note: localtime()->tm_sec won't compile if prototype is missing */
        local = localtime(&sec);
        clock_update.tv_sec = sec + 60 - local->tm_sec;
    }

    output_disabled--;
    return width;
}

void format_status_line(void)
{
    ListEntry *node;
    StatusField *field;
    int row, column, width;

    for (row = 0; row < status_height; row++) {
	column = 0;
	width = 0;
	for (node = statusfield_list[row]->head; node; node = node->next) {
	    field = (StatusField*)node->datum;

	    if ((column = statusfield_column(field)) >= columns)
		break;
	    width = format_statusfield(field);
	}

	for (column += width; column < columns; column++)
	    set_status_cell(row, column, true_status_pad, 0, status_attr);
    }
}

int update_status_line(Var *var)
{
    /* XXX optimization:  some code that calls update_status_line() without
     * any change in status_line could call display_status_line() directly,
     * avoiding reformatting (in particular, status_{int,var}_* execution). */
    format_status_line();
    display_status_line();
    return 1; /* for variable func */
}
