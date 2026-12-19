/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *  SPDX-License-Identifier: GPL-3.0-or-later
 ************************************************************************/

/* tf's regular expressions: Qt's (QRegularExpression, engine/qt/tfregex.cpp)
 * in QtFugue, and PCRE2's (text/tfregex.c) in the terminal program.
 *
 * The part of PCRE2's interface tf used, with tf's options built in:
 * DOTALL, DOLLAR_ENDONLY, and CASELESS when asked.  tf's strings are bytes;
 * Qt matches them as UTF-8 text when they are valid UTF-8, else as Latin-1,
 * and PCRE2 as UTF-8 when %utf8 is on.  Every offset here is a byte offset
 * into them.
 */

#ifndef TFREGEX_H
#define TFREGEX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tf_regex tf_regex;
typedef struct tf_match tf_match;

/* an offset pair of a group that took no part in the match */
#define TF_RE_UNSET ((size_t)-1)

/* NULL on error, with a message in errbuf and the byte offset of the error
 * in the pattern in *erroffset */
extern tf_regex *tf_regex_compile(const char *pattern, int caseless,
    char *errbuf, size_t errlen, size_t *erroffset);
extern void      tf_regex_optimize(tf_regex *re);	/* tf's "optimize" */
extern int       tf_regex_capture_count(const tf_regex *re);
extern void      tf_regex_free(tf_regex *re);

/* room for the offsets of a match of re */
extern tf_match *tf_match_create(const tf_regex *re);
extern void      tf_match_free(tf_match *m);
/* start and end of the whole match, then of each group: 2 * (groups + 1) */
extern size_t   *tf_match_ovector(tf_match *m);

/* Matches subject[0..len) from byte offset on (the text before it is still
 * seen by lookbehinds, and ^ doesn't match there).  Returns 1 + the highest
 * group that matched, as pcre2_match() did, or 0 for no match. */
extern int       tf_regex_match(const tf_regex *re, const char *subject,
    size_t len, size_t offset, tf_match *m);

/* the C locale changed: use its character classes from now on */
extern void      tf_regex_locale(void);

/* for tf's banner */
extern const char *tf_regex_version(void);

#ifdef __cplusplus
}
#endif

#endif /* TFREGEX_H */
