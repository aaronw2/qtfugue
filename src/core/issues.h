// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QUrl>

// GitHub's page for a new issue, begun with what is useful to know: nothing
// is sent until the user, signed in to GitHub there, submits it.
namespace Issues {
enum Kind { Bug, Feature };
// .github/ISSUE_TEMPLATE has the same questions, for those who start there
QUrl newIssue(Kind kind);
} // namespace Issues
