/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *  SPDX-License-Identifier: GPL-3.0-or-later
 ************************************************************************/

/* Decoding a server's text as xterm reads it, for a scrolling window of
 * lines: SGR (colours and styles, xterm's 256 colours and 24-bit colour)
 * becomes tf attributes; every other control sequence, string (OSC, DCS,
 * SOS, PM, APC) and escape is recognised and dropped whole.  Text is
 * UTF-8 (or Latin-1), so bytes 0x80-0x9f are text, never C1 controls,
 * as in xterm's UTF-8 mode.
 *
 * This file uses no tf globals: the tests call it directly. */

#ifndef XTERM_H
#define XTERM_H

#include "attrbits.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct XtermSink {
    void *ctx;
    /* a run of text, all with these attributes */
    void (*text)(void *ctx, const char *s, int len, attr_t attrs);
    /* a control that matters to a line: '\b', '\a' or '\t' */
    void (*control)(void *ctx, char c, attr_t attrs);
} XtermSink;

/* Decodes len bytes of s, starting with attrs; returns the attributes at
 * the end.  With colors 0, SGR only clears colours and styles (tf's
 * emulation=ansi_strip). */
attr_t xterm_decode(const char *s, int len, attr_t attrs, int colors,
    const XtermSink *sink);

/* The colour number for a 24-bit colour (0xRRGGBB): 256 and up, from the
 * colour table, or the nearest of xterm's 256 when the table is full. */
int xterm_rgb_color(uint32_t rgb);

/* The 24-bit value of any colour number (0-255 as xterm shows them). */
uint32_t xterm_color_rgb(int color);

/* The nearest of xterm's 256 colours (16-255, so the theme's ANSI
 * colours don't move it) to a 24-bit colour. */
int xterm_nearest(uint32_t rgb);

#ifdef __cplusplus
}
#endif

#endif /* XTERM_H */
