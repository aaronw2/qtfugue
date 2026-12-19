/*************************************************************************
 *  TinyFugue - programmable mud client
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

#ifndef UTF8_H
#define UTF8_H

/* UTF-8 text.
 *
 * tf keeps text as bytes everywhere: positions in the input buffer,
 * strlen(), substr() and regmatch() offsets all count bytes.  These
 * helpers let the screen code and the input editor step over whole
 * characters and know how many columns each one takes when %utf8 is on.
 *
 * Inside tf, '\0' is stored as the byte 0x80 (see mapchar() in util.h).
 * That byte never begins a UTF-8 character, so a 0x80 that is not part
 * of a valid sequence is still read as tf's stand-in for '\0'.
 */

#define U8_REPLACEMENT	"\357\277\275"	/* U+FFFD, shown for bad bytes */

/* Decode the character at s, which has avail (>= 1) bytes.  Returns its
 * length in bytes (always >= 1) and puts the code point in *cp, or -1 if
 * s does not begin a complete, valid UTF-8 sequence (then the length is 1).
 */
extern int  u8_decode(const char *s, int avail, long *cp);

/* Write the UTF-8 encoding of cp into buf (at least 4 bytes); returns
 * its length, or 0 if cp is not a Unicode scalar value. */
extern int  u8_encode(long cp, char *buf);

/* Columns taken on screen by code point cp (>= 0x80): 0, 1 or 2;
 * or -1 if it must not be sent to the terminal (C1 controls). */
extern int  u8_cpwidth(long cp);

/* Columns taken by the character at s as tf shows it: a control
 * character is shown as ^X, a bad byte as U+FFFD, so both take 1.
 * Its length in bytes goes in *nbytes. */
extern int  u8_charwidth(const char *s, int avail, int *nbytes);

/* Columns taken by len bytes of s, as tf shows them (tabs count as 1). */
extern int  u8_width(const char *s, int len);

/* The length of the longest prefix of s (len bytes) made of whole
 * characters that fits in maxwidth columns; its width goes in *width
 * if width is not NULL.  Characters of width 0 that follow are included. */
extern int  u8_fit(const char *s, int len, int maxwidth, int *width);

/* The offset of the character before (or after) offset pos in s. */
extern int  u8_prev(const char *s, int pos);
extern int  u8_next(const char *s, int pos, int len);

/* True if offset pos of s (len bytes) is inside a character, not at
 * the start of one. */
extern int  u8_inside(const char *s, int pos, int len);

/* The number of bytes at the end of s (len bytes) that begin a valid
 * UTF-8 sequence but do not complete it, so more input is needed. */
extern int  u8_incomplete(const char *s, int len);

#endif /* UTF8_H */
