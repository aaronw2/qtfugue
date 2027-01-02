// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "issues.h"

#include <QCoreApplication>
#include <QSysInfo>

QUrl Issues::newIssue(Kind kind)
{
    // in English, as the issues are; no names of worlds or people
    const QString about = QStringLiteral("QtFugue %1, Qt %2, %3 (%4)")
                              .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()),
                                   QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture());
    const QString body = (kind == Bug
                              ? QStringLiteral("**What happened?**\n\n\n**What did you expect?**\n\n\n"
                                               "**How can it be made to happen again?**\n\n\n")
                              : QStringLiteral("**What would you like QtFugue to do?**\n\n\n"
                                               "**What would it help you with?**\n\n\n"))
                         + QStringLiteral("---\n") + about + QLatin1Char('\n');
    // everything encoded: QUrlQuery would leave a + as it is, which means a space
    auto encoded = [](const QString &s) { return QString::fromLatin1(QUrl::toPercentEncoding(s)); };
    return QUrl(QStringLiteral("https://github.com/aaronw2/qtfugue/issues/new?template=%1&labels=%2&body=%3")
                    .arg(kind == Bug ? QStringLiteral("bug_report.md") : QStringLiteral("feature_request.md"),
                         kind == Bug ? QStringLiteral("bug") : QStringLiteral("enhancement"), encoded(body)),
                QUrl::StrictMode);
}
