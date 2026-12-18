// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "links.h"

#include <QRegularExpression>

QList<Links::Link> Links::find(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral("(?<![\\w@.])(?:https?://|www\\.)[^\\s<>\"\\x00-\\x1f\\x7f]+"),
        QRegularExpression::CaseInsensitiveOption);
    QList<Link> out;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        QString s = m.captured();
        // trailing punctuation, and closing brackets nothing opened
        for (;;) {
            if (s.isEmpty())
                break;
            const QChar last = s.back();
            if (QStringLiteral(".,;:!?'*").contains(last)) {
                s.chop(1);
                continue;
            }
            const int k = int(QStringLiteral(")]}").indexOf(last));
            if (k >= 0 && s.count(QStringLiteral("([{").at(k)) < s.count(last)) {
                s.chop(1);
                continue;
            }
            break;
        }
        const bool www = s.startsWith(QLatin1String("www."), Qt::CaseInsensitive);
        // "https://" alone, or "www." with nothing after it
        if (s.size() <= (www ? 4 : int(s.indexOf(QLatin1String("://"))) + 3))
            continue;
        QUrl url(www ? QStringLiteral("http://") + s : s, QUrl::TolerantMode);
        if (!url.isValid() || url.host().isEmpty() || !isWeb(url))
            continue;
        out.append({int(m.capturedStart()), int(s.size()), url});
    }
    return out;
}

bool Links::isWeb(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();
    return scheme == QLatin1String("http") || scheme == QLatin1String("https");
}
