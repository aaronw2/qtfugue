/*************************************************************************
 *  TinyFugue - programmable mud client
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* UTF-8 decoding and display widths; see utf8.h. */

#ifndef _XOPEN_SOURCE
# define _XOPEN_SOURCE 700	/* wcwidth() */
#endif
#include "tfconfig.h"
#include <wchar.h>
#include "utf8.h"

#ifdef _WIN32
# define wcwidth(c)	1	/* Windows has no such function */
#endif

#define UB(s, i)	((unsigned char)(s)[i])
#define is_cont(b)	(((b) & 0xC0) == 0x80)

/* Bytes in a sequence beginning with b, or 0 if b cannot begin one. */
static int seqlen(unsigned int b)
{
    if (b < 0x80) return 1;
    if (b >= 0xC2 && b <= 0xDF) return 2;
    if (b >= 0xE0 && b <= 0xEF) return 3;
    if (b >= 0xF0 && b <= 0xF4) return 4;
    return 0;
}

/* Whether b1 may follow the lead byte b0 (no overlong forms, surrogates,
 * or code points past U+10FFFF). */
static int second_ok(unsigned int b0, unsigned int b1)
{
    switch (b0) {
    case 0xE0: return b1 >= 0xA0 && b1 <= 0xBF;
    case 0xED: return b1 >= 0x80 && b1 <= 0x9F;
    case 0xF0: return b1 >= 0x90 && b1 <= 0xBF;
    case 0xF4: return b1 >= 0x80 && b1 <= 0x8F;
    default:   return is_cont(b1);
    }
}

int u8_decode(const char *s, int avail, long *cp)
{
    unsigned int b0 = UB(s, 0);
    int n = seqlen(b0), i;
    long c;

    if (n == 1) {
        *cp = b0;
        return 1;
    }
    if (n == 0 || avail < n || !second_ok(b0, UB(s, 1))) {
        *cp = -1;
        return 1;
    }
    c = b0 & (0x7F >> n);
    for (i = 1; i < n; i++) {
        if (!is_cont(UB(s, i))) {
            *cp = -1;
            return 1;
        }
        c = (c << 6) | (UB(s, i) & 0x3F);
    }
    *cp = c;
    return n;
}

int u8_encode(long cp, char *buf)
{
    unsigned char *b = (unsigned char *)buf;

    if (cp < 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return 0;
    if (cp < 0x80) {
        b[0] = cp;
        return 1;
    }
    if (cp < 0x800) {
        b[0] = 0xC0 | (cp >> 6);
        b[1] = 0x80 | (cp & 0x3F);
        return 2;
    }
    if (cp < 0x10000) {
        b[0] = 0xE0 | (cp >> 12);
        b[1] = 0x80 | ((cp >> 6) & 0x3F);
        b[2] = 0x80 | (cp & 0x3F);
        return 3;
    }
    b[0] = 0xF0 | (cp >> 18);
    b[1] = 0x80 | ((cp >> 12) & 0x3F);
    b[2] = 0x80 | ((cp >> 6) & 0x3F);
    b[3] = 0x80 | (cp & 0x3F);
    return 4;
}

int u8_cpwidth(long cp)
{
    int w;

    if (cp < 0xA0)
        return -1;		/* C1 controls: a terminal would obey them */
    w = wcwidth((wchar_t)cp);
    return w < 0 ? 1 : w;	/* unknown to this locale: guess 1 */
}

int u8_charwidth(const char *s, int avail, int *nbytes)
{
    long cp;
    int w;

    if (!(*s & 0x80)) {
        *nbytes = 1;
        return 1;
    }
    *nbytes = u8_decode(s, avail, &cp);
    if (cp < 0)
        return 1;
    w = u8_cpwidth(cp);
    return w < 0 ? 1 : w;
}

int u8_width(const char *s, int len)
{
    int i, n, width = 0;

    for (i = 0; i < len; i += n)
        width += u8_charwidth(s + i, len - i, &n);
    return width;
}

int u8_fit(const char *s, int len, int maxwidth, int *width)
{
    int i, n, w, total = 0;

    for (i = 0; i < len; i += n) {
        w = u8_charwidth(s + i, len - i, &n);
        if (total + w > maxwidth)
            break;
        total += w;
    }
    if (width) *width = total;
    return i;
}

int u8_prev(const char *s, int pos)
{
    int p, n;
    long cp;

    if (pos <= 0)
        return 0;
    for (p = pos - 1; p >= 0 && p >= pos - 4; p--) {
        if (!is_cont(UB(s, p))) {
            n = u8_decode(s + p, pos - p, &cp);
            if (cp >= 0 && p + n == pos)
                return p;
            break;
        }
    }
    return pos - 1;
}

int u8_next(const char *s, int pos, int len)
{
    long cp;

    if (pos >= len)
        return len;
    return pos + u8_decode(s + pos, len - pos, &cp);
}

int u8_inside(const char *s, int pos, int len)
{
    int p;
    long cp;

    if (pos <= 0 || pos >= len || !is_cont(UB(s, pos)))
        return 0;
    for (p = pos - 1; p >= 0 && p >= pos - 3; p--) {
        if (!is_cont(UB(s, p)))
            return p + u8_decode(s + p, len - p, &cp) > pos;
    }
    return 0;
}

int u8_incomplete(const char *s, int len)
{
    int p, n, i;

    for (p = len - 1; p >= 0 && p >= len - 3; p--) {
        if (is_cont(UB(s, p)))
            continue;
        n = seqlen(UB(s, p));
        if (n <= len - p)
            return 0;		/* complete, or not a lead byte */
        if (len - p >= 2 && !second_ok(UB(s, p), UB(s, p + 1)))
            return 0;
        for (i = p + 2; i < len; i++)
            if (!is_cont(UB(s, i)))
                return 0;
        return len - p;
    }
    return 0;
}
