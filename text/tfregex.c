/*************************************************************************
 *  TinyFugue - programmable mud client
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* The terminal program's regular expressions (tfregex.h), by PCRE2. */

#include "tfconfig.h"
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "variable.h"	/* for %utf8 */

static const uint8_t *re_tables = NULL;
static pcre2_compile_context *re_context = NULL;

struct tf_regex {
    pcre2_code *code;
    int groups;			/* capturing subexpressions */
};

/* ovector: the offsets of every group of the pattern; those that took no
 * part in the match are TF_RE_UNSET (which is also PCRE2_UNSET) */
struct tf_match {
    pcre2_match_data *data;
    int pairs;
    size_t ovector[1];		/* really 2 * pairs */
};

/* Character tables for the current locale, used by every regexp compiled
 * after this. */
void tf_regex_locale(void)
{
    const uint8_t *tables;

    if (!re_context && !(re_context = pcre2_compile_context_create(NULL)))
	return;
    if (!(tables = pcre2_maketables(NULL)))
	return;
    re_tables = tables;
    pcre2_set_character_tables(re_context, re_tables);
    /* Compiled regexps keep a pointer to the tables they were compiled with,
     * so the old tables can't be freed while any of them are alive. */
}

const char *tf_regex_version(void)
{
    static char version[40] = "PCRE2 ";
    if (!version[6])
	pcre2_config(PCRE2_CONFIG_VERSION, version + 6);
    return version;
}

tf_regex *tf_regex_compile(const char *pattern, int caseless,
    char *errbuf, size_t errlen, size_t *erroffset)
{
    tf_regex *re;
    int errcode = 0;
    uint32_t n = 0;
    PCRE2_SIZE eoffset = 0;
    /* PCRE2_DOTALL optimizes patterns starting with ".*" */
    uint32_t options = PCRE2_DOLLAR_ENDONLY | PCRE2_DOTALL |
	(caseless ? PCRE2_CASELESS : 0);

#ifdef PCRE2_MATCH_INVALID_UTF
    /* With %utf8 on, "." and character classes match whole characters,
     * \w and [[:alpha:]] know letters outside ASCII, and so does case.
     * Text that is not valid UTF-8 still matches what it can. */
    if (utf8mode)
	options |= PCRE2_UTF | PCRE2_UCP | PCRE2_MATCH_INVALID_UTF;
#endif

    re = XMALLOC(sizeof(*re));
    re->code = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED,
	options, &errcode, &eoffset, re_context);
    if (!re->code) {
	if (pcre2_get_error_message(errcode, (PCRE2_UCHAR *)errbuf, errlen) < 0)
	    snprintf(errbuf, errlen, "unknown error");
	*erroffset = eoffset;
	FREE(re);
	return NULL;
    }
    pcre2_pattern_info(re->code, PCRE2_INFO_CAPTURECOUNT, &n);
    re->groups = (int)n;
    return re;
}

/* Compile to machine code where PCRE2 can; it's only faster. */
void tf_regex_optimize(tf_regex *re)
{
    (void)pcre2_jit_compile(re->code, PCRE2_JIT_COMPLETE);
}

int tf_regex_capture_count(const tf_regex *re)
{
    return re->groups;
}

void tf_regex_free(tf_regex *re)
{
    if (!re) return;
    pcre2_code_free(re->code);
    FREE(re);
}

tf_match *tf_match_create(const tf_regex *re)
{
    int pairs = re->groups + 1;
    tf_match *m = XMALLOC(sizeof(*m) + (2 * pairs - 1) * sizeof(size_t));

    m->pairs = pairs;
    if (!(m->data = pcre2_match_data_create_from_pattern(re->code, NULL))) {
	FREE(m);
	return NULL;
    }
    return m;
}

void tf_match_free(tf_match *m)
{
    if (!m) return;
    pcre2_match_data_free(m->data);
    FREE(m);
}

size_t *tf_match_ovector(tf_match *m)
{
    return m->ovector;
}

int tf_regex_match(const tf_regex *re, const char *subject,
    size_t len, size_t offset, tf_match *m)
{
    const PCRE2_SIZE *ov;
    int i, result;

    result = pcre2_match(re->code, (PCRE2_SPTR)subject, len, offset,
	offset ? PCRE2_NOTBOL : 0, m->data, NULL);
    if (result < 0)
	return 0;
    if (result == 0) result = 1; /* shouldn't happen: data fits every group */
    ov = pcre2_get_ovector_pointer(m->data);
    for (i = 0; i < 2 * m->pairs; i++)
	m->ovector[i] = (i < 2 * result) ? ov[i] : TF_RE_UNSET;
    return result;
}
