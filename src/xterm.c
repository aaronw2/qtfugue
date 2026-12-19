/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *  SPDX-License-Identifier: GPL-3.0-or-later
 ************************************************************************/

/* xterm's escape sequences, for a window of lines (xterm.h).
 *
 * The parser is the DEC/xterm state machine (as described at
 * https://vt100.net/emu/dec_ansi_parser), cut to what a line needs:
 * escape and control sequences are always read whole, so a sequence the
 * window can't use (cursor movement, modes, titles, ...) disappears
 * instead of leaving junk on screen. */

#include <string.h>
#include "xterm.h"

enum state {
    GROUND,
    ESCAPE,		/* after ESC */
    ESCAPE_INTER,	/* ESC and intermediates (charset choice, ...) */
    CSI_PARAM,		/* ESC [ and parameters */
    CSI_IGNORE,		/* a malformed CSI, read to its end */
    STRING,		/* OSC, DCS, SOS, PM or APC, to ST or BEL */
    STRING_ESC		/* ESC inside a string: ST, if '\' follows */
};

#define MAXPARAM	32
#define MAXSUB		6	/* "38:2:<colourspace>:r:g:b" */

typedef struct Param {
    int n;		/* sub-parameters (separated by ':') */
    int v[MAXSUB];	/* -1 where empty */
} Param;

typedef struct Csi {
    int n;		/* parameters (separated by ';') */
    Param p[MAXPARAM];
    int private_marker;	/* '<', '=', '>' or '?': not SGR */
    int intermediate;	/* bytes 0x20-0x2f before the final byte */
} Csi;

static void csi_start(Csi *csi)
{
    csi->n = 1;
    csi->p[0].n = 1;
    csi->p[0].v[0] = -1;
    csi->private_marker = 0;
    csi->intermediate = 0;
}

static void csi_param_byte(Csi *csi, char c)
{
    Param *p = &csi->p[csi->n - 1];
    if (c >= '0' && c <= '9') {
	int *v = &p->v[p->n - 1];
	if (*v < 0) *v = 0;
	if (*v < 100000) *v = *v * 10 + (c - '0');
    } else if (c == ':') {
	if (p->n < MAXSUB)
	    p->v[p->n++] = -1;
    } else if (c == ';') {
	if (csi->n < MAXPARAM) {
	    p = &csi->p[csi->n++];
	    p->n = 1;
	    p->v[0] = -1;
	}
    } else {	/* '<' '=' '>' '?' */
	csi->private_marker = c;
    }
}

static int value(const Param *p, int i)
{
    return (i < p->n && p->v[i] > 0) ? p->v[i] : 0;
}

/* An extended colour (38, 48 or 58) at csi->p[*i]; returns its colour
 * number, or -1.  Moves *i past the parameters it used. */
static int extended_color(const Csi *csi, int *i)
{
    const Param *p = &csi->p[*i];
    int mode, r, g, b;

    if (p->n > 1) {		/* xterm's form: 38:5:N or 38:2:[cs]:R:G:B */
	mode = value(p, 1);
	if (mode == 5 && p->n >= 3) {
	    return value(p, 2) <= 255 ? value(p, 2) : -1;
	} else if (mode == 2 && p->n >= 5) {
	    int first = (p->n >= 6) ? 3 : 2;	/* colourspace id is optional */
	    r = value(p, first); g = value(p, first + 1); b = value(p, first + 2);
	} else {
	    return -1;
	}
    } else {			/* the older form: 38;5;N or 38;2;R;G;B */
	if (*i + 1 >= csi->n) return -1;
	mode = value(&csi->p[*i + 1], 0);
	if (mode == 5) {
	    if (*i + 2 >= csi->n) { *i = csi->n; return -1; }
	    *i += 2;
	    return value(&csi->p[*i], 0) <= 255 ? value(&csi->p[*i], 0) : -1;
	} else if (mode == 2) {
	    if (*i + 4 >= csi->n) { *i = csi->n; return -1; }
	    r = value(&csi->p[*i + 2], 0);
	    g = value(&csi->p[*i + 3], 0);
	    b = value(&csi->p[*i + 4], 0);
	    *i += 4;
	} else {
	    *i = csi->n;	/* unknown: the rest can't be read */
	    return -1;
	}
    }
    if (r > 255 || g > 255 || b > 255) return -1;
    return xterm_rgb_color(((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b);
}

static attr_t sgr(const Csi *csi, attr_t attrs, int colors)
{
    int i, color;

    if (!colors)
	return attrs & ~F_HWRITE;

    for (i = 0; i < csi->n; i++) {
	const Param *p = &csi->p[i];
	int code = value(p, 0);
	switch (code) {
	case 0:  attrs &= ~F_HWRITE;			break;
	case 1:  attrs |= F_BOLD;			break;
	case 2:  attrs |= F_DIM;			break;
	case 3:  attrs |= F_ITALIC;			break;
	case 4:	 /* 4:0 is "no underline"; 4:1-4:5 are kinds of underline */
	    if (p->n > 1 && value(p, 1) == 0) attrs &= ~F_UNDERLINE;
	    else attrs |= F_UNDERLINE;
	    break;
	case 5:  case 6:  attrs |= F_FLASH;		break;
	case 7:  attrs |= F_REVERSE;			break;
	case 9:  attrs |= F_STRIKE;			break;
	case 21: attrs |= F_UNDERLINE;			break;	/* double */
	case 22: attrs &= ~(F_BOLD | F_DIM);		break;
	case 23: attrs &= ~F_ITALIC;			break;
	case 24: attrs &= ~F_UNDERLINE;			break;
	case 25: attrs &= ~F_FLASH;			break;
	case 27: attrs &= ~F_REVERSE;			break;
	case 29: attrs &= ~F_STRIKE;			break;
	case 39: attrs &= ~F_FGCOLORS;			break;
	case 49: attrs &= ~F_BGCOLORS;			break;
	case 38: case 48: case 58:
	    color = extended_color(csi, &i);
	    if (color < 0 || code == 58) break;	/* 58: underline colour */
	    if (code == 38)
		attrs = (attrs & ~F_FGCOLORS) | fgcolor2attr(color);
	    else
		attrs = (attrs & ~F_BGCOLORS) | bgcolor2attr(color);
	    break;
	default:
	    if (code >= 30 && code <= 37)
		attrs = (attrs & ~F_FGCOLORS) | fgcolor2attr(code - 30);
	    else if (code >= 40 && code <= 47)
		attrs = (attrs & ~F_BGCOLORS) | bgcolor2attr(code - 40);
	    else if (code >= 90 && code <= 97)
		attrs = (attrs & ~F_FGCOLORS) | fgcolor2attr(code - 90 + 8);
	    else if (code >= 100 && code <= 107)
		attrs = (attrs & ~F_BGCOLORS) | bgcolor2attr(code - 100 + 8);
	    /* others (conceal, overline, fonts, ...) can't be shown */
	    break;
	}
    }
    return attrs;
}

attr_t xterm_decode(const char *s, int len, attr_t attrs, int colors,
    const XtermSink *sink)
{
    enum state state = GROUND;
    Csi csi = {0};
    const char *run = NULL;	/* start of the text not yet sent */
    int i;

#define FLUSH() \
    do { \
	if (run) { sink->text(sink->ctx, run, (int)(s + i - run), attrs); \
	    run = NULL; } \
    } while (0)

    for (i = 0; i < len; i++) {
	unsigned char c = (unsigned char)s[i];

	/* in any sequence: CAN and SUB cancel it, ESC starts another */
	if (state != GROUND) {
	    if (c == 0x18 || c == 0x1a) { state = GROUND; continue; }
	    if (c == 0x1b && state != STRING && state != STRING_ESC) {
		state = ESCAPE;
		continue;
	    }
	}

	switch (state) {
	case GROUND:
	    if (c == 0x1b) {
		FLUSH();
		state = ESCAPE;
	    } else if ((sink->csi8 && c == 0x9b) ||
		(!sink->csi8 && c == 0xc2 && i + 1 < len &&
		(unsigned char)s[i+1] == 0x9b))
	    {
		FLUSH();
		if (c == 0xc2) i++;
		csi_start(&csi);
		state = CSI_PARAM;
	    } else if (c < 0x20 || c == 0x7f) {
		FLUSH();
		if (c == '\b' || c == '\a' || c == '\t')
		    sink->control(sink->ctx, (char)c, attrs);
	    } else if (!run) {
		run = s + i;
	    }
	    break;

	case ESCAPE:
	    if (c == '[') {
		csi_start(&csi);
		state = CSI_PARAM;
	    } else if (c == ']' || c == 'P' || c == 'X' || c == '^' || c == '_') {
		state = STRING;
	    } else if (c >= 0x20 && c <= 0x2f) {
		state = ESCAPE_INTER;
	    } else if (c >= 0x30 && c <= 0x7e) {
		state = GROUND;		/* a two-byte escape: nothing to show */
	    } else if (c >= 0x80) {
		state = GROUND;		/* not an escape after all */
		i--;
	    } else if (c == '\b' || c == '\a' || c == '\t') {
		sink->control(sink->ctx, (char)c, attrs);
	    }
	    break;

	case ESCAPE_INTER:
	    if (c >= 0x30 && c <= 0x7e) {
		state = GROUND;
	    } else if (c >= 0x80) {
		state = GROUND;
		i--;
	    }
	    break;

	case CSI_PARAM:
	    if (c >= 0x30 && c <= 0x3f) {
		if (csi.intermediate) state = CSI_IGNORE;
		else csi_param_byte(&csi, (char)c);
	    } else if (c >= 0x20 && c <= 0x2f) {
		csi.intermediate = c;
	    } else if (c >= 0x40 && c <= 0x7e) {
		if (c == 'm' && !csi.private_marker && !csi.intermediate)
		    attrs = sgr(&csi, attrs, colors);
		state = GROUND;
	    } else if (c >= 0x80) {
		state = GROUND;		/* broken off: show what follows */
		i--;
	    } else if (c == '\b' || c == '\a' || c == '\t') {
		sink->control(sink->ctx, (char)c, attrs);	/* as xterm does */
	    }
	    break;

	case CSI_IGNORE:
	    if (c >= 0x40 && c <= 0x7e) state = GROUND;
	    break;

	case STRING:
	    if (c == 0x07) state = GROUND;	/* BEL ends an OSC */
	    else if (c == 0x1b) state = STRING_ESC;
	    break;

	case STRING_ESC:
	    if (c == '\\') {
		state = GROUND;			/* ST */
	    } else {
		state = ESCAPE;			/* ESC ended the string */
		i--;
	    }
	    break;
	}
    }
    FLUSH();
#undef FLUSH
    return attrs;
}

/* ---- colours ---- */

#define RGB_MAX		(65536 - 256)	/* colour numbers are 16 bits */
#define HASH_SIZE	(1 << 17)	/* a power of 2, over 2 * RGB_MAX */

static uint32_t rgb_table[RGB_MAX];
static int rgb_count = 0;
static uint16_t rgb_hash[HASH_SIZE];	/* table index + 1, or 0 */

static const int cube_level[6] = { 0x00, 0x5f, 0x87, 0xaf, 0xd7, 0xff };
static const uint32_t ansi_rgb[16] = {
    0x000000, 0xcd0000, 0x00cd00, 0xcdcd00, 0x0000ee, 0xcd00cd, 0x00cdcd, 0xe5e5e5,
    0x7f7f7f, 0xff0000, 0x00ff00, 0xffff00, 0x5c5cff, 0xff00ff, 0x00ffff, 0xffffff,
};

uint32_t xterm_color_rgb(int color)
{
    if (color < 0) return 0;
    if (color < 16) return ansi_rgb[color];
    if (color < 232) {
	int c = color - 16;
	return ((uint32_t)cube_level[c / 36] << 16) |
	    ((uint32_t)cube_level[c / 6 % 6] << 8) | (uint32_t)cube_level[c % 6];
    }
    if (color < 256) {
	uint32_t g = 8 + 10 * (uint32_t)(color - 232);
	return (g << 16) | (g << 8) | g;
    }
    if (color - 256 < rgb_count) return rgb_table[color - 256];
    return 0;
}

static long distance(uint32_t a, uint32_t b)
{
    long dr = (long)(a >> 16 & 0xff) - (long)(b >> 16 & 0xff);
    long dg = (long)(a >> 8 & 0xff) - (long)(b >> 8 & 0xff);
    long db = (long)(a & 0xff) - (long)(b & 0xff);
    return dr * dr + dg * dg + db * db;
}

int xterm_nearest(uint32_t rgb)
{
    int color, best = 16;
    long d, bestd = distance(rgb, xterm_color_rgb(16));
    for (color = 17; color < 256; color++) {
	d = distance(rgb, xterm_color_rgb(color));
	if (d < bestd) { bestd = d; best = color; }
    }
    return best;
}

int xterm_rgb_color(uint32_t rgb)
{
    uint32_t h;
    rgb &= 0xffffff;
    h = (uint32_t)((rgb * 2654435761u) >> 15) & (HASH_SIZE - 1);
    while (rgb_hash[h]) {
	if (rgb_table[rgb_hash[h] - 1] == rgb)
	    return 256 + rgb_hash[h] - 1;
	h = (h + 1) & (HASH_SIZE - 1);
    }
    if (rgb_count >= RGB_MAX)
	return xterm_nearest(rgb);	/* the table is full */
    rgb_table[rgb_count] = rgb;
    rgb_hash[h] = (uint16_t)(++rgb_count);
    return 256 + rgb_count - 1;
}
