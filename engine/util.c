/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/


/*
 * TF utilities.
 *
 * String utilities
 * Command line option parser
 * Time parser/formatter
 */

#include "tfconfig.h"
#include <locale.h>
#if !TF_QT
# include <langinfo.h>
#endif
#include <sys/types.h>
#include <sys/stat.h>
#include <math.h>	/* HUGE_VAL */
#include <limits.h>
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"	/* for tfio.h */
#include "search.h"	/* for tfio.h */
#include "tfio.h"
#include "output.h"	/* fix_screen() */
#include "signals.h"	/* core() */
#include "utf8.h"
#if !TF_QT
# include "tty.h"	/* reset_tty() */
#endif
#include "variable.h"
#include "parse.h"	/* for expression in nextopt() numeric option */

const struct timeval tvzero = { 0, 0 };	/* zero (useful in tvcmp()) */
char tf_ctype[0x100];
const int feature_locale = 1;
const int feature_subsecond = 1;
const int feature_ftime = 1;
const int feature_TZ = 1;
char current_opt = '\0';
AUTO_BUFFER(featurestr);

struct feature features[] = {
    { "256colors",	&feature_256colors, },
    { "core",		&feature_core, },
    { "float",		&feature_float },
    { "ftime",		&feature_ftime },
    { "history",	&feature_history },
    { "IPv6",		&feature_IPv6 },
    { "locale",		&feature_locale },
    { "MCCPv1",		&feature_MCCPv1 },
    { "MCCPv2",		&feature_MCCPv2 },
    { "process",	&feature_process },
    { "SOCKS",		&feature_SOCKS },
    { "ssl",		&feature_ssl },
    { "subsecond",	&feature_subsecond },
    { "TZ",		&feature_TZ, },
    { NULL,		NULL }
};



void init_util1(void)
{
    int i;
    const struct feature *f;

    for (i = 0; i < 0x100; i++) {
        tf_ctype[i] = 0;
    }

    tf_ctype['+']  |= IS_UNARY | IS_ADDITIVE | IS_ASSIGNPFX;
    tf_ctype['-']  |= IS_UNARY | IS_ADDITIVE | IS_ASSIGNPFX;
    tf_ctype['!']  |= IS_UNARY;
    tf_ctype['*']  |= IS_MULT | IS_ASSIGNPFX;
    tf_ctype['/']  |= IS_MULT | IS_ASSIGNPFX;
    tf_ctype[':']  |= IS_ASSIGNPFX;

    /* tf_ctype['.']  |= IS_ADDITIVE; */ /* doesn't work right */
    tf_ctype['"']  |= IS_QUOTE;
    tf_ctype['`']  |= IS_QUOTE;
    tf_ctype['\''] |= IS_QUOTE;
    tf_ctype['/']  |= IS_STATMETA;
    tf_ctype['%']  |= IS_STATMETA;
    tf_ctype['$']  |= IS_STATMETA;
    tf_ctype[')']  |= IS_STATMETA;
    tf_ctype['\n'] |= IS_STATMETA;
    tf_ctype['\\'] |= IS_STATMETA | IS_STATEND;
    tf_ctype[';']  |= IS_STATEND;
    tf_ctype['|']  |= IS_STATEND;

    tf_ctype['b']  |= IS_KEYSTART;  /* break */
    tf_ctype['d']  |= IS_KEYSTART;  /* do, done */
    tf_ctype['e']  |= IS_KEYSTART;  /* else, elseif, endif, exit */
    tf_ctype['i']  |= IS_KEYSTART;  /* if */
    tf_ctype['l']  |= IS_KEYSTART;  /* let */
    tf_ctype['r']  |= IS_KEYSTART;  /* return, result */
    tf_ctype['s']  |= IS_KEYSTART;  /* set */
    tf_ctype['t']  |= IS_KEYSTART;  /* then, test */
    tf_ctype['w']  |= IS_KEYSTART;  /* while */

    tf_ctype['B']  |= IS_KEYSTART;  /* BREAK */
    tf_ctype['D']  |= IS_KEYSTART;  /* DO, DONE */
    tf_ctype['E']  |= IS_KEYSTART;  /* ELSE, ELSEIF, ENDIF, EXIT */
    tf_ctype['I']  |= IS_KEYSTART;  /* IF */
    tf_ctype['L']  |= IS_KEYSTART;  /* LET */
    tf_ctype['R']  |= IS_KEYSTART;  /* RETURN, RESULT */
    tf_ctype['S']  |= IS_KEYSTART;  /* SET */
    tf_ctype['T']  |= IS_KEYSTART;  /* THEN, TEST */
    tf_ctype['W']  |= IS_KEYSTART;  /* WHILE */

    Stringtrunc(featurestr, 0);
    for (f = features; f->name; f++) {
	Stringadd(featurestr, *f->flag ? '+' : '-');
	Stringcat(featurestr, f->name);
	if (f[1].name) Stringadd(featurestr, ' ');
    }
}

/* Convert ascii string to printable string with "^X" forms. */
/* Returns pointer to static area; copy if needed. */
const conString *ascii_to_print(const char *str)
{
    STATIC_BUFFER(buffer);
    char c;

    for (Stringtrunc(buffer, 0); *str; str++) {
        if (utf8mode && (*str & 0x80)) {
            long cp;
            int n = u8_decode(str, 4, &cp);	/* stops at the '\0' */
            if (cp >= 0 && u8_cpwidth(cp) >= 0) {
                Stringncat(buffer, str, n);
                str += n - 1;
                continue;
            }
        }
        c = unmapchar(*str);
        if (c == '^' || c == '\\') {
            Stringadd(Stringadd(buffer, '\\'), c);
        } else if (is_print(c)) {
            Stringadd(buffer, c);
        } else if (is_cntrl(c)) {
            Stringadd(Stringadd(buffer, '^'), CTRL(c));
        } else {
            Sappendf(buffer, "\\0x%02x", (unsigned char)c);
        }
    }
    return CS(buffer);
}

/* Convert a printable string containing "^X" and "\nnn" to real ascii. */
/* "^@" and "\0" are mapped to '\200'. */
/* If dest is NULL, returns pointer to static area; copy if needed. */
const conString *print_to_ascii(String *dest, const char *src)
{
    STATIC_BUFFER(buf);

    if (!dest) {
	dest = buf;
	Stringtrunc(dest, 0);
    }
    while (*src) {
        if (*src == '^') {
            Stringadd(dest, *++src ? mapchar(CTRL(*src)) : '^');
            if (*src) src++;
        } else if (*src == '\\' && is_digit(*++src)) {
            char c;
            c = strtochr(src, (char**)&src);
            Stringadd(dest, mapchar(c));
        } else if (*src) {
            Stringadd(dest, *src++);
        } else {
            Stringadd(dest, '\\');	/* a lone '\' at the end */
        }
    }
    return CS(dest);
}

/* String handlers
 * These are heavily used functions, so speed is favored over simplicity.
 */

int enum2int(const char *str, long val, conString *vec, const char *msg)
{
    int i;
    STATIC_BUFFER(buf);
    const char *end, *prefix = "", *comma = ", ", *elide = " ... ";

    for (i = 0; vec[i].data; ++i) {
        if (str && cstrcmp(str, vec[i].data) == 0) return i;
    }
    if (str) {
        if (is_digit(*str)) {
	    val = strtoint(str, &end);
	    if (*end) val = -1;
	} else {
	    val = -1;
	}
    }
    if (val >= 0 && val < i) return val;
    Stringcpy(buf, "Valid values are: ");
    for (i = 0; vec[i].data; ++i) {
	if (vec[i].attrs & F_GAG) {
	    prefix = elide;
	} else {
	    Sappendf(buf, "%s%S (%d)", prefix, &vec[i], i);
	    prefix = comma;
	}
    }
    if (str)
	eprintf("Invalid %s value \"%s\".  %S", msg, str, buf);
    else
	eprintf("Invalid %s value %ld.  %S", msg, val, buf);
    return -1;
}


/* c may be escaped by preceeding it with e */
char *estrchr(const char *s, int c, int e)
{
    while (*s) {
        if (*s == c) return (char *)s;
        if (*s == e) {
            if (*++s) s++;
        } else s++;
    }
    return NULL;
}


/* like strcmp(), but allows NULL arguments.  A NULL arg is equal to
 * another NULL arg, but not to any non-NULL arg. */
int nullstrcmp(const char *s, const char *t)
{
    return (!s && !t) ? 0 :
	(!s && t) ? -257 :
	(s && !t) ? 257 :
	strcmp(s, t);
}

/* case-insensitive nullstrcmp() */
int nullcstrcmp(const char *s, const char *t)
{
    return (!s && !t) ? 0 :
	(!s && t) ? -257 :
	(s && !t) ? 257 :
	cstrcmp(s, t);
}

/* numarg
 * Converts argument to a nonnegative integer.  Returns -1 for failure.
 * The *str pointer will be advanced to beginning of next word.
 */
int numarg(const char **str)
{
    int result;
    if (is_digit(**str)) {
        result = strtoint(*str, str);
    } else {
        eprintf("invalid or missing numeric argument");
        result = -1;
        while (**str && !is_space(**str)) ++*str;
    }
    while (is_space(**str)) ++*str;
    return result;
}

/* stringarg
 * Returns pointer to first space-delimited word in *str.  *str is advanced
 * to next word.  If end != NULL, *end will get pointer to end of first word;
 * otherwise, word will be nul terminated.
 */
char *stringarg(char **str, const char **end)
{
    char *start;
    while (is_space(**str)) ++*str;
    for (start = *str; (**str && !is_space(**str)); ++*str) ;
    if (end) *end = *str;
    else if (**str) *((*str)++) = '\0';
    if (**str)
        while (is_space(**str)) ++*str;
    return start;
}

int stringliteral(String *dest, const char **str)
{
    char quote;

    if (dest->len > 0) Stringtrunc(dest, 0);
    quote = **str;
    for (++*str; **str && **str != quote; ++*str) {
        if (**str == '\\') {
            if ((*str)[1] == quote || (*str)[1] == '\\') {
                ++*str;
            } else if ((*str)[1] && pedantic) {
                warnprintf("the only legal escapes within this quoted "
		    "string are \\\\ and \\%c.  \\\\%c is the correct way to "
		    "write a literal \\%c inside a quoted string.",
		    quote, (*str)[1], (*str)[1]);
	    }
        }
        Stringadd(dest, **str);
    }
    if (!**str) {
        Sprintf(dest, "unmatched %c", quote);
        return 0;
    }
    ++*str;
    if (!dest->data) Stringtrunc(dest, 0); /* make sure data is allocated */
    return 1;
}


/* remove leading and trailing spaces.  Modifies s and *s */
char *stripstr(char *s)
{
    char *end;

    while (is_space(*s)) s++;
    if (*s) {
        for (end = s + strlen(s) - 1; is_space(*end); end--);
        *++end = '\0';
    }
    return s;
}


/* General command option parser

   startopt should be called before nextopt.  args is the argument list to be
   parsed, opts is a string containing a series of codes describing valid
   options.  A letter or digit indicates a valid option character.  A '-'
   indicates that no option is expected; the argument should directly follow
   the dash.  A punctuation character following an option code indicates that
   it takes an argument:
     ':' string
     '#' integer
     '@' time of the form "-h:m[:s[.f]]" or "-s[.f]".
   The '-' option code must always take an argument.  String arguments may be
   omitted.

   nextopt returns the next option character.  The new offset is returned in
   *offp.  If option takes a string argument, a pointer to it is returned in
   *arg; an integer argument is returned in *num; a time argument is returned
   in *tvp.  If end of options is reached, nextopt returns '\0'.  " - " or
   " -- " marks the end of options, and is consumed.  "\0", "=", or a word not
   beggining with "-" marks the end of options, and is not consumed.  If an
   invalid option is encountered, an error message is printed and '?' is
   returned.

   Option Syntax Rules:
      All options must be preceded by '-'.
      Options may be grouped after a single '-'.
      There must be no space between an option and its argument.
      String option-arguments may be quoted.  Quotes in the arg must be escaped.
      All options must precede operands.
      A '--' or '-' with no option may be used to mark the end of the options.
*/

static const conString *optstr;
static const char *options;
static int inword;

void startopt(const conString *args, const char *opts)
{
    optstr = args;
    options = opts;
    inword = 0;
}

char nextopt(const char **arg, ValueUnion *uval, int *type, int *offp)
{
    const char *q;
    char opt;
    const char *end;
    STATIC_BUFFER(buffer);

    current_opt = '\0';
    if (!inword) {
        while (is_space(optstr->data[*offp])) (*offp)++;
        if (optstr->data[*offp] != '-') {
            return '\0';
        } else {
            if (optstr->data[++(*offp)] == '-') {
		(*offp)++;
		if (optstr->data[*offp] && !is_space(optstr->data[*offp])) {
		    eprintf("invalid option syntax: --%c", optstr->data[*offp]);
		    goto nextopt_error;
		}
	    }
	    if (!optstr->data[*offp] || is_space(optstr->data[*offp])) {
                while (is_space(optstr->data[*offp])) ++(*offp);
                return '\0';
            }
        }
    } else if (optstr->data[*offp] == '=') {
        /* '=' ends, but isn't consumed, for stuff like: /def -t"foo"=bar */
        return '\0';
    }

    current_opt = opt = optstr->data[*offp];

    if ((is_digit(opt) || opt == ':') && (q = strchr(options, '-'))) {
	/* valid time/number option */
	opt = '-';
    } else if ((opt != '@' && opt != ':' && opt != '#') &&
	(q = strchr(options, opt)))
    {
	/* valid letter/punctuation option */
	++*offp;
    } else {
	/* invalid option */
        int dash=1;
        const char *p;
        STATIC_BUFFER(helpbuf);
        Stringtrunc(helpbuf, 0);
        if (opt != '?')
	    eprintf("invalid option"); /* eprintf() shows current_opt */
        for (p = options; *p; p++) {
	    if (dash || is_punct(p[1])) Stringcat(helpbuf, " -");
	    if (*p != '-') Stringadd(helpbuf, *p);
	    dash=0;
	    if (p[1] == ':') { Stringcat(helpbuf,"<string>");  p++; dash=1; }
	    if (p[1] == '#') { Stringcat(helpbuf,"<integer>"); p++; dash=1; }
	    if (p[1] == '@') { Stringcat(helpbuf,"<time>");    p++; dash=1; }
        }
	current_opt = '\0'; /* so it doesn't appear in "options:" message */
        eprintf("options:%S", helpbuf);
	goto nextopt_error;
    }

    q++;

    /* option takes a string or numeric_expression argument */
    if (*q == ':' || *q == '#') {
        Stringtrunc(buffer, 0);
        if (is_quote(optstr->data[*offp])) {
            end = optstr->data + *offp;
            if (!stringliteral(buffer, &end)) {
                eprintf("%S", buffer);
		goto nextopt_error;
            }
            *offp = end - optstr->data;
        } else {
            while (optstr->data[*offp] && !is_space(optstr->data[*offp]))
                Stringadd(buffer, optstr->data[(*offp)++]);
        }
	if (arg)
	    *arg = buffer->data;
	if (type) *type = TYPE_STR;

	/* option takes a numeric argument expression */
	if (*q == '#') {
	    Value *val = expr_value(buffer->data);
	    if (!val) {
		goto nextopt_error;
	    }
	    uval->ival = valint(val);
	    freeval(val);
	    if (type) *type = TYPE_INT;
	}

    /* option takes a dtime argument */
    } else if (*q == '@') {
	Value val[1];
	if (!parsenumber(optstr->data + *offp, &end, TYPE_DTIME, val)) {
            eprintf("%s", strerror(errno));
	    goto nextopt_error;
        }
	uval->tval = val->u.tval;
        *offp = end - optstr->data;
	if (type) *type = TYPE_DTIME;

    /* option takes no argument */
    } else {
        if (arg) *arg = NULL;
	if (type) *type = 0;
    }

    inword = (optstr->data[*offp] && !is_space(optstr->data[*offp]));
    return opt;

nextopt_error:
    current_opt = '\0';
    return '?';
}

int ch_timezone(Var *var)
{
    tzset();
    return 1;
}

int ch_locale(Var *var)
{
    const char *lang;

#define tf_setlocale(cat, name, value) \
    do { \
        lang = setlocale(cat, value); \
        if (lang) { \
            eprintf("%s category set to \"%s\" locale.", name, lang); \
        } else { \
            eprintf("Invalid locale for %s.", name); \
        } \
    } while (0)

    tf_setlocale(LC_CTYPE, "LC_CTYPE", "");
    tf_setlocale(LC_TIME,  "LC_TIME",  "");

#if !TF_QT
    /* Text is UTF-8 when the character set of the locale says so;
     * "/set utf8" can still change it afterwards. */
    {
        const char *codeset = nl_langinfo(CODESET);
        int is_utf8 = codeset &&
            (cstrcmp(codeset, "UTF-8") == 0 || cstrcmp(codeset, "utf8") == 0);
        if (is_utf8 != utf8mode) {
            /* at startup (var == NULL), there is nothing to redraw yet */
            utf8_quiet = !var;
            set_var_by_id(VAR_utf8, is_utf8);
            utf8_quiet = 0;
        }
    }
#endif

    /* XXX memory leak: old re_tables can't be freed if any compiled regexps
     * use it.  But we don't expect the user to change locales very often
     * (typically, locale is set at startup, and then never changed).
     */
    reset_pattern_locale();

    return 1;
}

void init_util2(void)
{
    ch_locale(NULL);
}




/* Converts a string to a numeric Value.
 * <typeset> is a bitmap of the types that are allowed.
 * *<endp> will get a pointer to the first character past the number.
 * If val is NULL, parsenumver() will allocate a Value.
 * Returns pointer to value for success, NULL for error.
 * Format	Type
 * ------	----
 * h:m[:s[.f]]	DTIME
 * i[.f]Ee	FLOAT
 * i[.f]	DTIME, DECIMAL, or FLOAT (depending typeset and length of <f>).
 * i		INT
 */
Value *parsenumber(const char *str, const char **caller_endp, int typeset,
    Value *val)
{
    int neg = 0, allocated, digits;
    char *endp;

    if ((allocated = !val))
	val = newval();


    for ( ; *str == '+' || *str == '-'; str++) {
        if (*str == '-') neg = !neg;
    }

    if (typeset & TYPE_INT) {
	val->type = TYPE_INT;
	errno = 0;
        val->u.ival = strtolong(str, &endp);
	if ((typeset & (TYPE_DTIME | TYPE_DECIMAL)) && (*endp == '.' || *endp == ':'))
	    goto parse_time;
	if (typeset & TYPE_FLOAT && (*endp == '.' || lcase(*endp) == 'e'))
	    goto parse_float;
	if (val->u.ival == LONG_MAX && errno) {
	    if (typeset & TYPE_FLOAT) goto parse_float;
	    eprintf("integer value too large");
	    goto fail;
	}
	if (neg) val->u.ival = -val->u.ival;
	goto success;
    }

parse_time:
    if (typeset & (TYPE_DTIME | TYPE_DECIMAL)) {
	val->type = (typeset & TYPE_DECIMAL) ? TYPE_DECIMAL : TYPE_DTIME;
	errno = 0;
        val->u.tval.tv_usec = 0;
        val->u.tval.tv_sec = strtolong(str, &endp);
	if (*endp == ':') {
	    val->type |= TYPE_HMS;
	    if (val->u.tval.tv_sec > 596523) /* will wrap when *3600 */
		goto time_overflow;
	    val->u.tval.tv_sec *= 3600;
	    endp++;
	    if (is_digit(*endp)) {
		long fieldval;
		fieldval = strtolong(endp, &endp);
		if (fieldval > 35791394) /* will wrap when *60 */
		    goto time_overflow;
		fieldval *= 60;
		val->u.tval.tv_sec += fieldval;
		if (val->u.tval.tv_sec < 0) /* wrapped */
		    goto time_overflow;
		if (*endp == ':') {
		    ++endp;
		    if (is_digit(*endp)) {
			fieldval = strtolong(endp, &endp);
			if (fieldval == LONG_MAX && errno) /* wrapped */
			    goto time_overflow;
			val->u.tval.tv_sec += fieldval;
			if (val->u.tval.tv_sec < 0) /* wrapped */
			    goto time_overflow;
		    }
		}
	    }
	    if (*endp == '.') {
		endp++;
		for (digits=0; digits < 6 && is_digit(*endp); digits++, endp++)
		    val->u.tval.tv_usec = 10*val->u.tval.tv_usec + (*endp-'0');
		while (digits++ < 6)
		    val->u.tval.tv_usec *= 10;
		while (is_digit(*endp))
		    endp++;
	    }
	} else if (*endp == '.') {
	    if (val->u.tval.tv_sec == LONG_MAX && errno) {
		if (typeset & TYPE_FLOAT) goto parse_float;
		goto time_overflow;
	    }
	    endp++;
	    for (digits = 0; digits < 6 && is_digit(*endp); digits++, endp++)
		val->u.tval.tv_usec = 10 * val->u.tval.tv_usec + (*endp - '0');
	    if ((is_digit(*endp) || lcase(*endp) == 'e') &&
		(typeset & TYPE_FLOAT))
		    goto parse_float;
	    while (digits++ < 6)
		val->u.tval.tv_usec *= 10;
	    while (is_digit(*endp))
		endp++;
	} else {
	    if (val->u.tval.tv_sec == LONG_MAX && errno) {
		if (typeset & TYPE_FLOAT) goto parse_float;
		goto time_overflow;
	    }
	}
	if (neg) {
	    val->u.tval.tv_sec = -val->u.tval.tv_sec;
	    val->u.tval.tv_usec = -val->u.tval.tv_usec;
	}
	goto success;

time_overflow:
	errno = ERANGE;
	eprintf("time value too large");
	goto fail;
    }

parse_float:
    val->type = TYPE_FLOAT;
    val->u.fval = strtod(str, &endp);
    if (val->u.fval == HUGE_VAL && errno == ERANGE) {
        eprintf("numeric value too large");
        goto fail;
    }
    if (neg) val->u.fval = -val->u.fval;
    goto success;

success:
    if (caller_endp) *caller_endp = endp;
    val->count = 1;
    val->name = NULL;
    val->sval = NULL;
    return val;

fail:
    /* some callers use *val anyway: leave no part of it unset */
    val->type = TYPE_INT;
    val->u.ival = 0;
    val->count = 1;
    val->name = NULL;
    val->sval = NULL;
    if (allocated)
	freeval(val);
    return NULL;
}


/* Converts a time-of-day to an absolute time within the last 24h.
 * BUG: doesn't handle switches to/from daylight savings time. (?)
 */
void gettime(struct timeval *tvp)
{
#ifndef _WIN32
    gettimeofday(tvp, NULL);
#else
    /* C11's (Windows' timeval has a long for seconds, not a time_t) */
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    tvp->tv_sec = (long)ts.tv_sec;
    tvp->tv_usec = (long)(ts.tv_nsec / 1000);
#endif
}

void abstime(struct timeval *tvp)
{
    struct tm *tm;
    time_t now;

    time(&now);
    tm = localtime(&now);
    tm->tm_hour = tvp->tv_sec / 3600;
    tm->tm_min = (tvp->tv_sec / 60) % 60;
    tm->tm_sec = tvp->tv_sec % 60;
    tm->tm_isdst = -1;
    tvp->tv_sec = mktime(tm);
    if (tvp->tv_sec > now)
        tvp->tv_sec -= 24 * 60 * 60;
    /* don't touch tvp->tv_usec */
}

static inline void normalize_time(struct timeval *tvp)
{
    while (tvp->tv_usec < (tvp->tv_sec > 0 ? 0 : -999999)) {
        tvp->tv_sec--;
        tvp->tv_usec += 1000000;
    }
    while (tvp->tv_usec > (tvp->tv_sec < 0 ? 0 : 999999)) {
        tvp->tv_sec++;
        tvp->tv_usec -= 1000000;
    }
}

/* a = b - c */
void tvsub(struct timeval *a, const struct timeval *b, const struct timeval *c)
{
    a->tv_sec = b->tv_sec - c->tv_sec;
    a->tv_usec = b->tv_usec - c->tv_usec;
    normalize_time(a);
}

/* a = b + c */
void tvadd(struct timeval *a, const struct timeval *b, const struct timeval *c)
{
    a->tv_sec = b->tv_sec + c->tv_sec;
    a->tv_usec = b->tv_usec + c->tv_usec;
    normalize_time(a);
}

void append_usec(String *buf, long usec, int truncflag)
{
    Sappendf(buf, ".%06ld", usec);
    if (truncflag) {
        int i;
        for (i = 1; i < 6; i++)
            if (buf->data[buf->len - i] != '0') break;
        Stringtrunc(buf, buf->len - i + 1);
    }
}

/* appends a formatted time string to buf.
 * If fmt is NULL, trailing zeros are omitted.
 */
void tftime(String *buf, const conString *fmt, const struct timeval *intv)
{
    STATIC_STRING(defaultfmt, "%c", 0);
    STATIC_STRING(Ffmt, "%Y-%m-%d", 0);
    STATIC_STRING(Tfmt, "%H:%M:%S", 0);
    struct timeval tv = *intv;

    if (!fmt || strcmp(fmt->data, "@") == 0) {
        if (tv.tv_sec < 0 || tv.tv_usec < 0) {
	    tv.tv_usec = -tv.tv_usec;
	    if (tv.tv_sec == 0) Stringadd(buf, '-');
	    /* if (sec < 0), Sprintf will take care of the '-'.
	     * We shouldn't, because negating sec could cause overflow. */
	}
        Sappendf(buf, "%ld", tv.tv_sec);
	append_usec(buf, tv.tv_usec, !fmt);
    } else {
	int i, start, oldlen;
        static char fmtbuf[4] = "%?";
        time_t adj_sec, adj_usec;

        if (!*fmt->data) fmt = defaultfmt;
        adj_sec = tv.tv_sec;
        adj_usec = tv.tv_usec;
        if (tv.tv_usec < 0) { adj_sec -= 1; adj_usec += 1000000; }
	for (start = i = 0; i < fmt->len; i++) {
            if (fmt->data[i] != '%') {
                /* do nothing */
	    } else {
		SStringoncat(buf, fmt, start, i - start);
		oldlen = buf->len;
		if (++i >= fmt->len) {
		    /* a lone '%' at the end is just a '%' */
		    start = i - 1;
		    break;
		}
		if (fmt->data[i] == '@') {
		    tftime(buf, NULL, &tv);
		} else if (fmt->data[i] == '.') {
		    Sappendf(buf, "%06ld", adj_usec);
		} else if (fmt->data[i] == 's') {
		    Sappendf(buf, "%ld", adj_sec);
		} else if (fmt->data[i] == 'F') {
		    tftime(buf, Ffmt, &tv);
		} else if (fmt->data[i] == 'T') {
		    tftime(buf, Tfmt, &tv);
		} else {
		    struct tm *tm;
		    int j = 1;
		    tm = localtime(&adj_sec);
		    fmtbuf[j] = fmt->data[i];
		    if ((fmtbuf[j] == 'E' || fmtbuf[j] == 'O') && i + 1 < fmt->len)
			fmtbuf[++j] = fmt->data[++i];
		    fmtbuf[++j] = '\0';
		    if (tm) {
			Stringtrunc(buf, buf->len + 32);
			buf->len += strftime(buf->data + buf->len, 32, fmtbuf, tm);
		    }
		}
		if (buf->charattrs || fmt->charattrs)
		    extend_charattrs(buf, oldlen,
			fmt->charattrs ? fmt->charattrs[i] : 0);
		start = i+1;
	    }
        }
	SStringoncat(buf, fmt, start, i - start);
    }
}

void die(const char *why, int err)
{
    fix_screen();
#if !TF_QT
    reset_tty();
#endif
    if ((errno = err)) perror(why);
    else {
        fputs(why, stderr);
        fputc('\n', stderr);
    }
    exit(1);
}

