// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// tf's regular expressions on QRegularExpression (see tfregex.h).

#include "tfregex.h"

#include <QByteArray>
#include <QRegularExpression>
#include <QString>
#include <QStringDecoder>
#include <QVector>

#include <cstring>

struct tf_regex {
    QRegularExpression re;
    int groups = 0;
};

struct tf_match {
    QVector<size_t> ovector;
};

namespace {

// tf's bytes as Qt's text, and where each UTF-16 unit starts in the bytes
// (with one more entry: the end).
struct Text {
    QByteArray bytes;
    QString text;
    QVector<int> byteAt;	// UTF-16 index -> byte offset
    bool latin1 = false;

    void set(const char *s, size_t len)
    {
        bytes = QByteArray(s, qsizetype(len));
        // a byte order mark is kept as a character, so offsets stay right
        QStringDecoder utf8(QStringDecoder::Utf8,
                            QStringDecoder::Flag::Stateless | QStringDecoder::Flag::ConvertInitialBom);
        text = utf8.decode(bytes);
        latin1 = utf8.hasError();
        if (latin1)	// as old MUDs send, and as the output view shows it
            text = QString::fromLatin1(bytes);
        byteAt.resize(text.size() + 1);
        if (latin1) {
            for (int i = 0; i <= text.size(); ++i)
                byteAt[i] = i;
            return;
        }
        // valid UTF-8: the lead byte gives each character's length
        int b = 0, u = 0;
        while (b < bytes.size()) {
            const uchar c = uchar(bytes.at(b));
            const int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
            const int units = n == 4 ? 2 : 1;	// 4 bytes: a surrogate pair
            if (u + units > text.size())
                break;
            for (int k = 0; k < units; ++k)
                byteAt[u++] = b;
            b += n;
        }
        if (u != text.size() || b != bytes.size()) {
            // never expected: Qt read the bytes otherwise; take them as Latin-1
            text = QString::fromLatin1(bytes);
            latin1 = true;
            byteAt.resize(text.size() + 1);
            for (int i = 0; i <= text.size(); ++i)
                byteAt[i] = i;
            return;
        }
        byteAt[u] = b;
    }

    // the UTF-16 index of a byte offset (the next character's, inside one)
    int indexOf(size_t offset) const
    {
        if (latin1)
            return int(qMin<size_t>(offset, size_t(text.size())));
        int lo = 0, hi = int(byteAt.size()) - 1;
        while (lo < hi) {
            const int mid = (lo + hi) / 2;
            if (size_t(byteAt[mid]) < offset)
                lo = mid + 1;
            else
                hi = mid;
        }
        return lo;
    }
};

// The last subject converted: tf matches each line against every trigger,
// so the same line comes again and again.  tf runs in one thread.
thread_local Text lastSubject;

const Text &subjectText(const char *s, size_t len)
{
    if (size_t(lastSubject.bytes.size()) != len || std::memcmp(lastSubject.bytes.constData(), s, len) != 0)
        lastSubject.set(s, len);
    return lastSubject;
}

// tf compiles with PCRE2_DOLLAR_ENDONLY: $ matches only at the very end, not
// also before a final newline.  Qt has no such option, so $ becomes \z.
// PCRE2 ignores DOLLAR_ENDONLY in multiline mode, so a pattern that turns
// that on with (?m) is left alone.
// origin: for each character of the result, its index in p.
QString dollarEndOnly(const QString &p, QVector<int> *origin = nullptr)
{
    static const QRegularExpression multiline(QStringLiteral("\\(\\?[a-zA-Z^-]*m"));
    const bool rewrite = p.contains(QLatin1Char('$')) && !p.contains(multiline);
    QString out;
    out.reserve(p.size() + 4);
    if (origin)
        origin->clear();
    auto put = [&](const QString &t, int from) {
        out += t;
        if (origin)
            for (int k = 0; k < t.size(); ++k)
                origin->append(from);
    };
    auto copy = [&](int from, int n) {	// p[from, from + n) as it is
        for (int k = 0; k < n && from + k < p.size(); ++k)
            put(QString(p.at(from + k)), from + k);
    };
    bool inClass = false, quoted = false;
    for (int i = 0; i < p.size(); ++i) {
        const QChar c = p.at(i);
        if (!rewrite) {
            copy(i, 1);
        } else if (quoted) {	// \Q...\E: literal
            if (c == QLatin1Char('\\') && i + 1 < p.size() && p.at(i + 1) == QLatin1Char('E')) {
                quoted = false;
                copy(i++, 2);
            } else {
                copy(i, 1);
            }
        } else if (c == QLatin1Char('\\') && i + 1 < p.size()) {
            if (!inClass && p.at(i + 1) == QLatin1Char('Q'))
                quoted = true;
            copy(i++, 2);
        } else if (inClass) {
            const int posix = c == QLatin1Char('[') && i + 1 < p.size() && p.at(i + 1) == QLatin1Char(':')
                ? int(p.indexOf(QStringLiteral(":]"), i + 2)) : -1;	// [:alpha:]
            if (posix > 0) {
                copy(i, posix + 2 - i);
                i = posix + 1;
            } else {
                if (c == QLatin1Char(']'))
                    inClass = false;
                copy(i, 1);
            }
        } else if (c == QLatin1Char('[')) {
            inClass = true;
            copy(i, 1);
            // a ] first in the class (after an optional ^) is literal
            if (i + 1 < p.size() && p.at(i + 1) == QLatin1Char('^'))
                copy(++i, 1);
            if (i + 1 < p.size() && p.at(i + 1) == QLatin1Char(']'))
                copy(++i, 1);
        } else if (c == QLatin1Char('(') && p.mid(i, 3) == QLatin1String("(?#")
                   && p.indexOf(QLatin1Char(')'), i) > 0) {	// a comment
            const int close = int(p.indexOf(QLatin1Char(')'), i));
            copy(i, close + 1 - i);
            i = close;
        } else if (c == QLatin1Char('$')) {
            put(QStringLiteral("\\z"), i);
        } else {
            copy(i, 1);
        }
    }
    if (origin)
        origin->append(int(p.size()));	// the end
    return out;
}

void copyMessage(const QString &message, char *buf, size_t len)
{
    if (!buf || len == 0)
        return;
    const QByteArray m = message.toUtf8();
    const size_t n = qMin(size_t(m.size()), len - 1);
    std::memcpy(buf, m.constData(), n);
    buf[n] = '\0';
}

} // namespace

extern "C" {

tf_regex *tf_regex_compile(const char *pattern, int caseless, char *errbuf, size_t errlen,
                           size_t *erroffset)
{
    Text p;
    p.set(pattern, std::strlen(pattern));
    QRegularExpression::PatternOptions options = QRegularExpression::DotMatchesEverythingOption;
    if (caseless)
        options |= QRegularExpression::CaseInsensitiveOption;
    QVector<int> origin;
    QRegularExpression re(dollarEndOnly(p.text, &origin), options);
    if (!re.isValid()) {
        copyMessage(re.errorString(), errbuf, errlen);
        if (erroffset) {
            const int at = origin.value(int(re.patternErrorOffset()), int(p.text.size()));
            *erroffset = size_t(p.byteAt.value(at, int(p.bytes.size())));
        }
        return nullptr;
    }
    auto *r = new tf_regex;
    r->re = re;
    r->groups = re.captureCount();
    return r;
}

void tf_regex_optimize(tf_regex *re)
{
    re->re.optimize();	// compiled now, with the JIT where Qt has it
}

int tf_regex_capture_count(const tf_regex *re)
{
    return re->groups;
}

void tf_regex_free(tf_regex *re)
{
    delete re;
}

tf_match *tf_match_create(const tf_regex *re)
{
    auto *m = new tf_match;
    m->ovector.fill(TF_RE_UNSET, 2 * (re->groups + 1));
    return m;
}

void tf_match_free(tf_match *m)
{
    delete m;
}

size_t *tf_match_ovector(tf_match *m)
{
    return m->ovector.data();
}

int tf_regex_match(const tf_regex *re, const char *subject, size_t len, size_t offset, tf_match *m)
{
    const Text &s = subjectText(subject, len);
    if (offset > len)
        return 0;
    const QRegularExpressionMatch match = re->re.match(s.text, s.indexOf(offset));
    if (!match.hasMatch())
        return 0;
    const int pairs = int(m->ovector.size() / 2);
    for (int i = 0; i < pairs; ++i) {
        const qsizetype start = match.capturedStart(i), end = match.capturedEnd(i);
        const bool set = i <= match.lastCapturedIndex() && start >= 0;
        m->ovector[2 * i] = set ? size_t(s.byteAt.at(start)) : TF_RE_UNSET;
        m->ovector[2 * i + 1] = set ? size_t(s.byteAt.at(end)) : TF_RE_UNSET;
    }
    return match.lastCapturedIndex() + 1;
}

void tf_regex_locale(void)
{
    // Qt matches Unicode text, whatever the C locale is
}

const char *tf_regex_version(void)
{
    static QByteArray v = QByteArray("Qt ") + qVersion();
    return v.constData();
}

} // extern "C"
