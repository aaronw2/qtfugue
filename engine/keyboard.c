/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/
/**************************************************
 * Fugue keyboard handling.
 * Handles all keyboard input and keybindings.
 **************************************************/

#include "tfconfig.h"
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"	/* for tfio.h */
#include "search.h"
#include "tfio.h"
#include "macro.h"	/* Macro, find_macro(), do_macro()... */
#include "utf8.h"
#include "tfqt.h"
#include "keyboard.h"
#include "output.h"	/* iput(), idel(), redraw()... */
#include "screen.h"	/* more_above() */
#include "history.h"	/* history_sub() */
#include "expand.h"	/* macro_run() */
#include "cmdlist.h"
#include "variable.h"	/* unsetvar() */

static int literal_next = FALSE;
#if !TF_QT
static TrieNode *keynode = NULL;	/* current node matched by input */
#endif
static int kbnum_internal = 0;

int pending_line = FALSE;
static int line_from_server = 0;	/* a trigger entered pending_line */
int pending_input = FALSE;
struct timeval keyboard_time;

static int  dokey_newline(void);
static int  replace_input(String *line);
static void handle_input_string(const char *input, unsigned int len);


STATIC_BUFFER(scratch);                 /* buffer for manipulating text */
#if !TF_QT
STATIC_BUFFER(current_input);           /* unprocessed keystrokes */
#endif
static TrieNode *keytrie = NULL;        /* root of keybinding trie */

AUTO_BUFFER(keybuf);                    /* input buffer */
int keyboard_pos = 0;                   /* current position in buffer */

/*
 * Some dokey operations are implemented internally with names like
 * DOKEY_FOO; others are implemented as macros in stdlib.tf with names
 * like /dokey_foo.  handle_dokey_command() looks first for an internal
 * function in efunc_table[], then for a macro, so all operations can be done
 * with "/dokey foo".  Conversely, internally-implemented operations should
 * have macros in stdlib.tf of the form "/def dokey_foo = /dokey foo",
 * so all operations can be performed with "/dokey_foo".
 */
enum {
#define gencode(id) DOKEY_##id
#include "keylist.h"
#undef gencode
};

static const char *efunc_table[] = {
#define gencode(id) #id
#include "keylist.h"
#undef gencode
};

#define kbnumval	(kbnum ? atoi(kbnum->data) : 1)


void init_keyboard(void)
{
    gettime(&keyboard_time);
}

/* Find the macro associated with <key> sequence. */
Macro *find_key(const char *key)
{
    return (Macro *)trie_find(keytrie, (unsigned char*)key);
}

int bind_key(Macro *spec, const char *key)
{
    int status = intrie(&keytrie, spec, (const unsigned char*)key);
    if (status < 0) {
        eprintf("'%S' is %s an existing keybinding.",
            ascii_to_print(key),
            (status == TRIE_SUPER) ? "prefixed by" : "a prefix of");
        return 0;
    }
    return 1;
}

void unbind_key(const char *key)
{
    untrie(&keytrie, (const unsigned char*)key);
#if !TF_QT
    keynode = NULL;  /* in case it pointed to a node that no longer exists */
#endif
}

#if !TF_QT
/* With %mouse on, the terminal sends "ESC [ < button ; column ; row" and "M"
 * (pressed) or "m" (released).  Returns the length of the report that s starts
 * with, 0 if it doesn't start with one, or -1 if the rest hasn't come yet. */
static int mouse_report(const char *s, int len, int *button, int *pressed)
{
    static const char start[] = "\033[<";
    int i, fields = 0, digits = 0;

    if (len < 3) return 0;	/* for all we know, a key */
    if (strncmp(s, start, 3) != 0) return 0;
    *button = 0;
    for (i = 3; i < len && i < 32; i++) {
	if (is_digit(s[i])) {
	    if (++digits > 6) return 0;
	    if (fields == 0) *button = *button * 10 + (s[i] - '0');
	} else if (!digits) {
	    return 0;
	} else if (s[i] == ';' && fields < 2) {
	    fields++;
	    digits = 0;
	} else if ((s[i] == 'M' || s[i] == 'm') && fields == 2) {
	    *pressed = s[i] == 'M';
	    return i + 1;
	} else {
	    return 0;
	}
    }
    return i < 32 ? -1 : 0;
}

/* returns 0 at EOF, 1 otherwise */
int handle_keyboard_input(int read_flag)
{
    char buf[64];
    const char *s;
    int i, count = 0, limit;
    static int key_start = 0;
    static int input_start = 0;
    static int place = 0;
    static int eof = 0;

    /* Solaris select() incorrectly reports the terminal as readable if
     * the user typed LNEXT or FLUSH, when in fact there is nothing to read.
     * So we wait for read() to return 0 several times in a row
     * (hopefully, more times than anyone would realistically type FLUSH in
     * a row) before deciding it's EOF.
     */

    if (eof < 100 && read_flag) {
        /* read a block of text */
        if ((count = read(STDIN_FILENO, buf, sizeof(buf))) < 0) {
            /* error or interrupt */
            if (errno == EINTR) return 1;
            die("handle_keyboard_input: read", errno);
        } else if (count > 0) {
            /* something was read */
	    eof = 0;
            gettime(&keyboard_time);
        } else {
            /* nothing was read, and nothing is buffered */
	    /* Don't close stdin; we might be wrong (solaris bug), and we
	     * don't want the fd to be reused anyway. */
	    eof++;
        }
    }

    if (count == 0 && place == 0)
	goto end;

    for (i = 0; i < count; i++) {
        if (istrip) buf[i] &= 0x7F;
        if (utf8mode && (buf[i] & 0x80) && meta_esc != META_ON) {
	    /* part of a UTF-8 character */
        } else if (buf[i] & 0x80) {
	    if (!literal_next &&
		(meta_esc == META_ON || (!is_print(buf[i]) && meta_esc)))
	    {
		Stringadd(current_input, '\033');
		buf[i] &= 0x7F;
	    }
	    if (!is_print(buf[i]))
		buf[i] &= 0x7F;
        }
        Stringadd(current_input, mapchar(buf[i]));
    }

    s = current_input->data;
    if (!s) /* no good chars; current_input not yet allocated */
	goto end;
    /* Wait for the rest of a UTF-8 character that read() split. */
    limit = current_input->len -
	(utf8mode ? u8_incomplete(s, current_input->len) : 0);
    while (place < limit) {
        if (!keynode) keynode = keytrie;
        if ((pending_input = pending_line))
            break;
        if (literal_next) {
            place++;
            key_start++;
            literal_next = FALSE;
            continue;
        }
	if (getintvar(VAR_mouse)) {
	    int button, pressed;
	    int n = mouse_report(s + key_start, current_input->len - key_start,
		&button, &pressed);
	    if (n < 0) {		/* wait for the rest */
		place = current_input->len;
		keynode = NULL;
		break;
	    } else if (n > 0) {
		Macro *macro = NULL;
		handle_input_string(s + input_start, key_start - input_start);
		place = key_start = input_start = key_start + n;
		keynode = NULL;  /* before do_macro(), for reentrance */
		button &= ~(4 | 8 | 16);	/* shift, meta, ctrl */
		if (pressed && button == 64) {
		    /* at the top, stay there: morescroll() would go on to
		     * scroll in blank lines */
		    if (more_above(display_screen))
			macro = find_macro("key_wheelup");
		} else if (pressed && button == 65) {
		    macro = find_macro("key_wheeldown");
		}
		if (macro) do_macro(macro, NULL, 0, USED_KEY, 0);
		continue;
	    } else if (!keynode && place > key_start) {
		place = key_start;	/* it wasn't a report after all */
	    }
	}
        while (place < current_input->len && keynode && keynode->children)
            keynode = keynode->u.child[(unsigned char)s[place++]];
        if (!keynode) {
            /* No keybinding match; check for builtins. */
            if (s[key_start] == '\n' || s[key_start] == '\r') {
                handle_input_string(s + input_start, key_start - input_start);
                place = input_start = ++key_start;
                dokey_newline();
                /* handle_input_line(); */
            } else if (s[key_start] == '\b' || s[key_start] == '\177') {
                handle_input_string(s + input_start, key_start - input_start);
                place = input_start = ++key_start;
                do_kbdel(kb_charpos(-kbnumval));
		reset_kbnum();
            } else if (kbnum && is_digit(s[key_start]) &&
		key_start == input_start)
	    {
		int n;
		SStringcpy(scratch, kbnum);
		Stringadd(scratch, s[key_start]);
		place = input_start = ++key_start;
		n = kbnumval < 0 ? -kbnumval : kbnumval;
		if (max_kbnum > 0 && n > max_kbnum)
		    Sprintf(scratch, "%c%ld", kbnumval<0 ? '-' : '+',
			(long)max_kbnum);
		setstrvar(&special_var[VAR_kbnum], CS(scratch), FALSE);
            } else {
                /* No builtin; try a suffix. */
                place = ++key_start;
            }
            keynode = NULL;
        } else if (!keynode->children) {
            /* Total match; process everything up to here and call the macro. */
	    int kbnumlocal = 0;
            Macro *macro = (Macro *)keynode->u.datum;
            handle_input_string(s + input_start, key_start - input_start);
            key_start = input_start = place;
            keynode = NULL;  /* before do_macro(), for reentrance */
	    if (kbnum) {
		kbnum_internal = kbnumlocal = atoi(kbnum->data);
		reset_kbnum();
	    }
            do_macro(macro, NULL, 0, USED_KEY, kbnumlocal);
	    kbnum_internal = 0;
        } /* else, partial match; just hold on to it for now. */
    }

    /* Process everything up to a possible match. */
    handle_input_string(s + input_start, key_start - input_start);

    /* Shift the window if there's no pending partial match. */
    if (key_start >= current_input->len) {
        Stringtrunc(current_input, 0);
        place = key_start = 0;
    }
    input_start = key_start;
    if (pending_line && !read_depth)
        handle_input_line();
end:
    return eof < 100;
}
#endif /* !TF_QT */

/* Add extra copies of the first rl bytes of input at the cursor. */
static void add_repeats(const char *input, int rl, int extra)
{
    for (; extra > 0; extra--) {
	Stringncat(keybuf, input, rl);
	keyboard_pos += rl;
    }
}

/* Update the input window and keyboard buffer. */
static void handle_input_string(const char *input, unsigned int len)
{
    int putlen = len, extra = 0, rl = 1;

    if (len == 0) return;
    if (kbnum) {
	if (kbnumval > 1) {
	    extra = kbnumval - 1;
	    /* a count repeats the first character, which with %utf8 on
	     * can be more than one byte */
	    if (utf8mode) u8_charwidth(input, len, &rl);
	    putlen = len + extra * rl;
	}
	reset_kbnum();
    }

    /* if this is a fresh line, input history is already synced;
     * if user deleted line, input history is already synced;
     * if called from replace_input, we don't want input history synced.
     */
    if (keybuf->len) sync_input_hist();

    if (keyboard_pos == keybuf->len) {                    /* add to end */
	add_repeats(input, rl, extra);
	Stringncat(keybuf, input, len);
    } else if (insert) {                                  /* insert in middle */
        Stringcpy(scratch, keybuf->data + keyboard_pos);
        Stringtrunc(keybuf, keyboard_pos);
	add_repeats(input, rl, extra);
        Stringncat(keybuf, input, len);
        SStringcat(keybuf, CS(scratch));
    } else if (utf8mode) {                            /* overwrite chars */
	/* replace as many characters as are being typed */
	int i, end = keyboard_pos, n;
	for (i = 0; i < (int)len; i += n) {
	    u8_charwidth(input + i, len - i, &n);
	    end = u8_next(keybuf->data, end, keybuf->len);
	}
	for (i = 0; i < extra; i++)
	    end = u8_next(keybuf->data, end, keybuf->len);
        Stringcpy(scratch, keybuf->data + end);
        Stringtrunc(keybuf, keyboard_pos);
	add_repeats(input, rl, extra);
        Stringncat(keybuf, input, len);
        SStringcat(keybuf, CS(scratch));
    } else if (keyboard_pos + len + extra < keybuf->len) {    /* overwrite */
	while (extra) {
	    keybuf->data[keyboard_pos++] = *input;
	    extra--;
	}
	memcpy(keybuf->data + keyboard_pos, input, len);
    } else {                                              /* write past end */
        Stringtrunc(keybuf, keyboard_pos);
	add_repeats(input, rl, extra);
        Stringncat(keybuf, input, len);
    }                      
    keyboard_pos += len;
    iput(putlen);
}


struct Value *handle_input_command(String *args, int offset)
{
    handle_input_string(args->data + offset, args->len - offset);
    return shareval(val_one);
}


/*
 *  Builtin key functions.
 */

struct Value *handle_dokey_command(String *args, int offset)
{
    const char **ptr;
    STATIC_BUFFER(buffer);
    Macro *macro;
    int n;

    /* XXX We use kbnum_internal here, but a macro would use the local %kbnum.
     * It is possible (though unadvisable) for a macro to change the local
     * %kbnum before this point, making this code behave differently than
     * a /dokey_foo macro would.  Fetching the actual local %kbnum here would
     * make the behavior the same, but is a step in the wrong direction;
     * a better solution would be to make the local %kbnum non-modifiable
     * by macro code (but variable.c doesn't yet support const). */
    n = kbnum_internal ? kbnum_internal : 1;

    ptr = (const char **)bsearch((void*)(args->data + offset),
        (void*)efunc_table,
        sizeof(efunc_table)/sizeof(char*), sizeof(char*), cstrstructcmp);

    if (!ptr) {
        SStringocat(Stringcpy(buffer, "dokey_"), CS(args), offset);
        if ((macro = find_macro(buffer->data)))
            return newint(do_macro(macro, NULL, 0, USED_NAME, 0));
        else eprintf("No editing function %s", args->data + offset); 
        return shareval(val_zero);
    }

    switch (ptr - efunc_table) {

    case DOKEY_CLEAR:      return newint(clear_display_screen());
    case DOKEY_FLUSH:      return newint(screen_end(0));
    case DOKEY_LNEXT:      return newint(literal_next = TRUE);
    case DOKEY_NEWLINE:    return newint(dokey_newline());
    case DOKEY_PAUSE:      return newint(pause_screen());
    case DOKEY_RECALLB:    return newint(replace_input(recall_input(-n,0)));
    case DOKEY_RECALLBEG:  return newint(replace_input(recall_input(-n,2)));
    case DOKEY_RECALLEND:  return newint(replace_input(recall_input(n,2)));
    case DOKEY_RECALLF:    return newint(replace_input(recall_input(n,0)));
    case DOKEY_REDRAW:     return newint(redraw());
    case DOKEY_REFRESH:    return newint((logical_refresh(), keyboard_pos));
    case DOKEY_SEARCHB:    return newint(replace_input(recall_input(-n,1)));
    case DOKEY_SEARCHF:    return newint(replace_input(recall_input(n,1)));
    case DOKEY_SELFLUSH:   return newint(selflush());
    default:               return shareval(val_zero); /* impossible */
    }
}

static int dokey_newline(void)
{
    reset_outcount(NULL);
    inewline();
    /* We might be in the middle of a macro (^M -> /dokey newline) now,
     * so we can't process the input now, or weird things will happen with
     * current_command and mecho.  So we just set a flag and wait until
     * later when things are cleaner.
     */
    pending_line = TRUE;
    line_from_server = !!from_server;
    return 1;  /* return value isn't really used */
}

static int replace_input(String *line)
{
    if (!line) {
        dobell(1);
        return 0;
    }
    if (keybuf->len) {
        Stringtrunc(keybuf, keyboard_pos = 0);
        logical_refresh();
    }
    handle_input_string(line->data, line->len);
    return 1;
}

int do_kbdel(int place)
{
    place = kb_snap(place, place < keyboard_pos ? -1 : 1);
    if (place >= 0 && place < keyboard_pos) {
        Stringcpy(scratch, keybuf->data + keyboard_pos);
        SStringcat(Stringtrunc(keybuf, place), CS(scratch));
        idel(place);
    } else if (place > keyboard_pos && place <= keybuf->len) {
        Stringcpy(scratch, keybuf->data + place);
        SStringcat(Stringtrunc(keybuf, keyboard_pos), CS(scratch));
        idel(place);
    } else {
        dobell(1);
    }
    sync_input_hist();
    return keyboard_pos;
}

/* Move pos out of the middle of a character, in direction dir. */
int kb_snap(int pos, int dir)
{
    if (utf8mode)
        while (u8_inside(keybuf->data, pos, keybuf->len))
            pos += dir;
    return pos;
}

/* The offset n characters after (n < 0: before) the cursor; past either
 * end of the line, as far past as there were characters left over. */
int kb_charpos(int n)
{
    int pos = keyboard_pos;

    if (!utf8mode) return pos + n;
    for (; n > 0 && pos < keybuf->len; n--)
        pos = u8_next(keybuf->data, pos, keybuf->len);
    for (; n < 0 && pos > 0; n++)
        pos = u8_prev(keybuf->data, pos);
    return pos + n;
}

/* With %utf8 on, a character outside ASCII counts as part of a word. */
static int is_inword(char c)
{
    const char *punct = wordpunct;
    return is_alnum(c) || (utf8mode && (c & 0x80)) ||
	(c && punct && strchr(punct, c));
}

int do_kbword(int start, int dir)
{
    int stop = (dir < 0) ? -1 : keybuf->len;
    int place = start<0 ? 0 : start>keybuf->len ? keybuf->len : start;
    place -= (dir < 0);

    while (place != stop && !is_inword(keybuf->data[place])) place += dir;
    while (place != stop && is_inword(keybuf->data[place])) place += dir;
    return place + (dir < 0);
}

int do_kbmatch(int start)
{
    static const char *braces = "(){}[]";
    const char *type;
    int dir, stop, depth = 0;
    int place = start<0 ? 0 : start>keybuf->len ? keybuf->len : start;

    while (1) {
        if (place >= keybuf->len) return -1;
        if ((type = strchr(braces, keybuf->data[place]))) break;
        ++place;
    }
    dir = ((type - braces) % 2) ? -1 : 1;
    stop = (dir < 0) ? -1 : keybuf->len;
    do {
        if      (keybuf->data[place] == type[0])   depth++;
        else if (keybuf->data[place] == type[dir]) depth--;
        if (depth == 0) return place;
    } while ((place += dir) != stop);
    return -1;
}

#if TF_QT
/* A line typed in the GUI: put it in tf's input buffer as if it had been
 * typed and Enter pressed.  main_loop() runs it (or a tf read() takes it). */
void tfq_submit_line(const char *line, int len)
{
    Stringtrunc(keybuf, keyboard_pos = 0);
    Stringncat(keybuf, line, len);
    keyboard_pos = keybuf->len;
    pending_line = TRUE;
    line_from_server = 0;
}
#endif

int handle_input_line(void)
{
    String *line;
    int result, old_from_server = from_server;

    SStringcpy(scratch, CS(keybuf));
    Stringtrunc(keybuf, keyboard_pos = 0);
    pending_line = FALSE;

    if (*scratch->data == '^') {
        if (!(line = history_sub(scratch))) {
            oputs("% No match.");
            return 0;
        }
        SStringcpy(keybuf, CS(line));
        iput(keyboard_pos = keybuf->len);
        inewline();
        Stringtrunc(keybuf, keyboard_pos = 0);
    } else
        line = scratch;

    if (kecho)
	tfprintf(tferr, "%S%S%A", kprefix, line, getattrvar(VAR_kecho_attr));
    gettime(&line->time);
    record_input(CS(line));
    readsafe = 1;
    from_server = line_from_server;
    result = macro_run(CS(line), 0, NULL, 0, sub, "\bUSER");
    from_server = old_from_server;
    readsafe = 0;
    return result;
}


typedef struct Keycode {
    const char *name, *code;
} Keycode;

/* The key names /def -B and keycode() know, with xterm's codes for them
 * (those it sends with %keypad on, for the keys where that matters).
 * This list is sorted by tolower(name)! */
static Keycode keycodes[] = {
    { "Backspace",     "\177" },
    { "Clear EOL",     NULL },
    { "Clear EOS",     NULL },
    { "Clear Screen",  NULL },
    { "Delete",        "\033[3~" },
    { "Delete Line",   NULL },
    { "Down",          "\033OB" },
    { "F0",            NULL },
    { "F1",            "\033OP" },
    { "F10",           "\033[21~" },
    { "F11",           "\033[23~" },
    { "F12",           "\033[24~" },
    { "F13",           "\033[25~" },
    { "F14",           "\033[26~" },
    { "F15",           "\033[28~" },
    { "F16",           "\033[29~" },
    { "F17",           "\033[31~" },
    { "F18",           "\033[32~" },
    { "F19",           "\033[33~" },
    { "F2",            "\033OQ" },
    { "F3",            "\033OR" },
    { "F4",            "\033OS" },
    { "F5",            "\033[15~" },
    { "F6",            "\033[17~" },
    { "F7",            "\033[18~" },
    { "F8",            "\033[19~" },
    { "F9",            "\033[20~" },
    { "Home",          "\033OH" },
    { "Home Down",     NULL },
    { "Insert",        "\033[2~" },
    { "Insert Line",   NULL },
    { "KP1",           "\033Ow" },
    { "KP2",           "\033Ou" },
    { "KP3",           "\033Oy" },
    { "KP4",           "\033Oq" },
    { "KP5",           "\033Os" },
    { "Left",          "\033OD" },
    { "PgDn",          "\033[6~" },
    { "PgUp",          "\033[5~" },
    { "Right",         "\033OC" },
    { "Scroll Down",   NULL },
    { "Scroll Up",     NULL },
    { "Up",            "\033OA" }
};

#define N_KEYCODES	(sizeof(keycodes)/sizeof(Keycode))

const char *get_keycode(const char *name)
{
    Keycode *keycode;

    keycode = (Keycode *)bsearch(name, keycodes, N_KEYCODES,
        sizeof(Keycode), cstrstructcmp);
    return !keycode ? NULL : keycode->code ? keycode->code : "";
}
