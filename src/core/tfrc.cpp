// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tfrc.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>

namespace {

struct Option {
    QChar letter;
    QString value;	// unquoted
    QChar quote;	// the quote it was written with, or null
    int start = 0, end = 0;	// where it is in the line
};

struct ParsedDef {
    bool disabled = false;	// written as ";/def"
    QList<Option> options;
    QString name;
    QString rest;	// what follows the name
    int optionsEnd = 0;	// where the options end in the line
    int nameEnd = 0;	// and the name
};

bool isSpace(QChar c)
{
    return c == QLatin1Char(' ') || c == QLatin1Char('\t');
}

bool isQuote(QChar c)
{
    return c == QLatin1Char('\'') || c == QLatin1Char('"') || c == QLatin1Char('`');
}

// tf's stringliteral(): inside quotes only \\ and \<quote> are escapes
bool readQuoted(const QString &s, int *i, QString *out)
{
    const QChar q = s.at(*i);
    out->clear();
    for (++*i; *i < s.size(); ++*i) {
        QChar c = s.at(*i);
        if (c == q) {
            ++*i;
            return true;
        }
        if (c == QLatin1Char('\\') && *i + 1 < s.size()
            && (s.at(*i + 1) == q || s.at(*i + 1) == QLatin1Char('\\')))
            c = s.at(++*i);
        *out += c;
    }
    return false;	// unmatched quote
}

bool parseDef(const QString &line, ParsedDef *def)
{
    int i = 0;
    while (i < line.size() && isSpace(line.at(i)))
        ++i;
    if (line.mid(i, 1) == QLatin1String(";")) {
        def->disabled = true;
        ++i;
    }
    if (line.mid(i, 5).compare(QLatin1String("/def "), Qt::CaseInsensitive) != 0
        && line.mid(i, 5).compare(QLatin1String("/def\t"), Qt::CaseInsensitive) != 0)
        return false;
    i += 4;
    for (;;) {
        while (i < line.size() && isSpace(line.at(i)))
            ++i;
        if (i + 1 >= line.size() || line.at(i) != QLatin1Char('-'))
            break;
        if (line.at(i + 1) == QLatin1Char('-')) {	// "--" ends the options
            i += 2;
            break;
        }
        Option o;
        o.start = i;
        o.letter = line.at(i + 1);
        i += 2;
        if (i < line.size() && isQuote(line.at(i))) {
            o.quote = line.at(i);
            if (!readQuoted(line, &i, &o.value))
                return false;
        } else {
            while (i < line.size() && !isSpace(line.at(i)))
                o.value += line.at(i++);
        }
        o.end = i;
        def->options << o;
    }
    def->optionsEnd = i;
    while (i < line.size() && !isSpace(line.at(i)) && line.at(i) != QLatin1Char('='))
        def->name += line.at(i++);
    def->nameEnd = i;
    def->rest = line.mid(i).trimmed();
    return true;
}

int colorNumber(const QString &name)
{
    bool ok = false;
    const int n = name.toInt(&ok);
    if (ok)
        return (n >= 0 && n <= 255) ? n : -1;
    for (int c = 0; c < 256; ++c)
        if (Highlights::tfColorName(c).compare(name, Qt::CaseInsensitive) == 0)
            return c;
    return -1;
}

// B, u, C<fg>, Cbg<bg>, separated by commas where tf needs them
bool parseAttrs(const QString &a, HighlightRule *r)
{
    int i = 0;
    while (i < a.size()) {
        const QChar c = a.at(i++);
        if (c == QLatin1Char(','))
            continue;
        if (c == QLatin1Char('B')) {
            r->bold = true;
        } else if (c == QLatin1Char('u')) {
            r->underline = true;
        } else if (c == QLatin1Char('C')) {
            int j = i;
            while (j < a.size() && a.at(j) != QLatin1Char(','))
                ++j;
            QString name = a.mid(i, j - i);
            i = j;
            const bool bg = name.startsWith(QLatin1String("bg"));
            const int n = colorNumber(bg ? name.mid(2) : name);
            if (n < 0)
                return false;
            (bg ? r->background : r->foreground) = n;
        } else {
            return false;	// an attribute the dialog can't show
        }
    }
    return r->hasStyle();
}

} // namespace

bool TfDef::parseHighlight(const QString &line, HighlightRule *rule)
{
    ParsedDef def;
    if (!parseDef(line, &def))
        return false;
    HighlightRule r;
    if (!def.rest.isEmpty() && def.rest != QLatin1String("=")) {
        // a body that plays a sound is the dialog's too; any other is more
        // than a highlight
        const QString body = def.rest.startsWith(QLatin1Char('=')) ? def.rest.mid(1).trimmed() : QString();
        if (!body.startsWith(QLatin1String("/play ")))
            return false;
        r.sound = body.mid(6).trimmed();
        if (r.sound.startsWith(QLatin1String("-v"))) {
            const int space = int(r.sound.indexOf(QLatin1Char(' ')));
            bool ok = false;
            r.soundVolume = r.sound.mid(2, space - 2).toInt(&ok);
            if (space < 0 || !ok || r.soundVolume < 1 || r.soundVolume > 100)
                return false;
            r.sound = r.sound.mid(space).trimmed();
        }
        if (!Highlights::isSoundName(r.sound))
            return false;
    }
    r.enabled = !def.disabled;
    bool trigger = false, regexp = false, attrs = false;
    for (const Option &o : std::as_const(def.options)) {
        switch (o.letter.unicode()) {
        case 'p': {
            bool ok = false;
            r.priority = o.value.toInt(&ok);
            if (!ok)
                return false;
            break;
        }
        case 'F':
        case 'q':
            if (!o.value.isEmpty())
                return false;
            break;
        case 'P': {
            if (attrs)
                return false;
            int k = 0;
            while (k < o.value.size() && o.value.at(k).isDigit())
                ++k;
            r.part = k ? o.value.left(k).toInt() : 0;
            if (r.part > 9 || !parseAttrs(o.value.mid(k), &r))
                return false;
            attrs = true;
            break;
        }
        case 'a':
            if (attrs || !parseAttrs(o.value, &r))
                return false;
            r.part = HighlightRule::WholeLine;
            attrs = true;
            break;
        case 'm':
            regexp = o.value == QLatin1String("regexp");
            if (!regexp)
                return false;
            break;
        case 't': {
            trigger = true;
            QString p = o.value;
            if (p.startsWith(QLatin1String("(?i)"))) {
                r.caseInsensitive = true;
                p = p.mid(4);
            } else if (p.startsWith(QLatin1String("(?-i)"))) {
                r.caseInsensitive = false;
                p = p.mid(5);
            } else {
                r.caseInsensitive = !Highlights::tfCaseSensitive(p);
            }
            r.pattern = p;
            break;
        }
        case 'w':
            r.world = o.value;
            break;
        default:
            return false;
        }
    }
    if (!trigger || !regexp || (!attrs && r.sound.isEmpty()) || r.pattern.isEmpty())
        return false;
    r.inTfrc = true;
    *rule = r;
    return true;
}

static QString attrOption(const HighlightRule &r)
{
    if (!r.hasStyle())
        return QString();	// only a sound
    return r.part == HighlightRule::WholeLine
        ? QStringLiteral("-a") + r.tfAttributes()
        : QStringLiteral("-P%1").arg(r.part) + r.tfAttributes();
}

QString TfDef::rewrite(const QString &line, const HighlightRule &r)
{
    ParsedDef def;
    if (line.isEmpty() || !parseDef(line, &def)) {
        QString out = QStringLiteral("/def -p%1 -F").arg(r.priority);
        if (!r.sound.isEmpty())
            out += QStringLiteral(" -q");	// no "Trigger in world" message
        if (r.hasStyle())
            out += QLatin1Char(' ') + attrOption(r);
        if (!r.world.isEmpty())
            out += QStringLiteral(" -w") + r.world;
        out += QStringLiteral(" -mregexp -t") + Highlights::tfQuote(r.effectivePattern());
        if (!r.sound.isEmpty())
            out += QStringLiteral(" = ") + Highlights::playCommand(r);
        return r.enabled ? out : QLatin1Char(';') + out;
    }
    // replace the values in place, from the end so positions hold
    QString out = line;
    bool hasP = false, hasW = false, hasAttrs = false, hasQ = false;
    for (const Option &o : std::as_const(def.options)) {
        hasW = hasW || o.letter == QLatin1Char('w');
        hasQ = hasQ || o.letter == QLatin1Char('q');
        hasAttrs = hasAttrs || o.letter == QLatin1Char('a') || o.letter == QLatin1Char('P');
    }
    HighlightRule old;
    if (!parseHighlight(line, &old) || old.sound != r.sound || old.soundVolume != r.soundVolume) {
        out.truncate(def.nameEnd);
        while (!out.isEmpty() && isSpace(out.back()))
            out.chop(1);
        if (!r.sound.isEmpty())
            out += QStringLiteral(" = ") + Highlights::playCommand(r);
    }
    for (int k = int(def.options.size()) - 1; k >= 0; --k) {
        const Option &o = def.options.at(k);
        QString text;
        switch (o.letter.unicode()) {
        case 'p':
            hasP = true;
            text = QStringLiteral("-p%1").arg(r.priority);
            break;
        case 'P':
        case 'a':
            text = attrOption(r);
            break;
        case 't':
            // a new -w goes just before -t
            if (!hasW && !r.world.isEmpty())
                text = QStringLiteral("-w") + r.world + QLatin1Char(' ');
            if (!hasAttrs && r.hasStyle())
                text += attrOption(r) + QLatin1Char(' ');
            if (!hasQ && !r.sound.isEmpty())
                text += QStringLiteral("-q ");
            text += QStringLiteral("-t")
                + Highlights::tfQuote(r.effectivePattern(),
                                      o.quote.isNull() ? QLatin1Char('\'') : o.quote);
            break;
        case 'w':
            text = r.world.isEmpty() ? QString() : QStringLiteral("-w") + r.world;
            break;
        default:
            continue;
        }
        int end = o.end;
        if (text.isEmpty())	// dropped: take the space after it too
            while (end < out.size() && isSpace(out.at(end)))
                ++end;
        out.replace(o.start, end - o.start, text);
    }
    if (!hasP) {
        const int at = out.indexOf(QLatin1String("def"), 0, Qt::CaseInsensitive) + 3;
        out.insert(at, QStringLiteral(" -p%1").arg(r.priority));
    }
    // on or off
    int i = 0;
    while (i < out.size() && isSpace(out.at(i)))
        ++i;
    const bool off = out.mid(i, 1) == QLatin1String(";");
    if (off && r.enabled)
        out.remove(i, 1);
    else if (!off && !r.enabled)
        out.insert(i, QLatin1Char(';'));
    return out;
}

QString TfDef::purgeCommand(const QString &line)
{
    ParsedDef def;
    HighlightRule r;
    if (!parseDef(line, &def) || !parseHighlight(line, &r))
        return QString();
    // -msimple: the trigger must be exactly this pattern.  (tf refuses -P
    // in a /purge without -mregexp, so the priority, -F and world narrow it.)
    QString cmd = QStringLiteral("/purge -msimple");
    QString trigger;
    for (const Option &o : std::as_const(def.options)) {
        switch (o.letter.unicode()) {
        case 'p':
        case 'w':
            cmd += QStringLiteral(" -") + o.letter + o.value;
            break;
        case 'F':
            cmd += QStringLiteral(" -F");
            break;
        case 't':
            trigger = o.value;
            break;
        default:
            break;
        }
    }
    return cmd + QStringLiteral(" -t") + Highlights::tfQuote(trigger);
}

// ---- TfrcFile ----

QString TfrcFile::defaultPath()
{
    const QString home = QDir::homePath();
    for (const QString &p : {Paths::tfrc(), home + QStringLiteral("/.tfrc"), home + QStringLiteral("/tfrc"),
                             QStringLiteral("./.tfrc"), QStringLiteral("./tfrc")}) {
        if (QFileInfo(p).isFile())
            return QFileInfo(p).absoluteFilePath();
    }
    return QString();
}

bool TfrcFile::load(const QString &path)
{
    m_path = path;
    m_loaded = false;
    m_lines.clear();
    m_original.clear();
    QFile f(path);
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly))
        return false;
    m_original = f.readAll();
    // tf reads bytes; a .tfrc is usually ASCII or UTF-8
    const QString text = QString::fromUtf8(m_original);
    m_eol = text.contains(QLatin1String("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n");
    m_lines = text.split(m_eol);
    m_finalEol = text.endsWith(m_eol) || text.isEmpty();
    if (m_finalEol && !m_lines.isEmpty())
        m_lines.removeLast();
    m_loaded = true;
    return true;
}

QList<HighlightRule> TfrcFile::highlights() const
{
    QList<HighlightRule> out;
    for (int i = 0; i < m_lines.size(); ++i) {
        // a line ending in \ continues on the next: leave those alone
        if (m_lines.at(i).endsWith(QLatin1Char('\\'))
            || (i > 0 && m_lines.at(i - 1).endsWith(QLatin1Char('\\'))))
            continue;
        HighlightRule r;
        if (TfDef::parseHighlight(m_lines.at(i), &r)) {
            r.tfrcLine = i;
            r.tfrcText = m_lines.at(i);
            out << r;
        }
    }
    return out;
}

bool TfrcFile::save(const QList<HighlightRule> &rules, QStringList *tfCommands, QString *error)
{
    tfCommands->clear();
    if (!m_loaded) {
        *error = QObject::tr("There is no .tfrc to write to.");
        return false;
    }
    if (!unchanged(QObject::tr("Highlights"), error))
        return false;

    QStringList lines = m_lines;
    QList<bool> removed(lines.size(), false);
    QStringList added;
    bool changed = false;
    const QList<HighlightRule> before = highlights();
    for (const HighlightRule &old : before) {
        const HighlightRule *now = nullptr;
        for (const HighlightRule &r : rules)
            if (r.inTfrc && r.tfrcLine == old.tfrcLine)
                now = &r;
        const QString oldText = lines.at(old.tfrcLine);
        if (!now) {
            removed[old.tfrcLine] = true;
            changed = true;
            if (old.enabled)
                *tfCommands << TfDef::purgeCommand(oldText);
        } else if (!now->sameRule(old)) {
            const QString text = TfDef::rewrite(oldText, *now);
            lines[old.tfrcLine] = text;
            changed = true;
            if (old.enabled)
                *tfCommands << TfDef::purgeCommand(oldText);
            if (now->enabled)
                *tfCommands << text.trimmed();
        }
    }
    for (const HighlightRule &r : rules) {
        if (r.inTfrc && r.tfrcLine < 0) {
            const QString text = TfDef::rewrite(QString(), r);
            added << text;
            changed = true;
            if (r.enabled)
                *tfCommands << text;
        }
    }
    if (!changed)
        return true;

    if (!write(lines, removed, added, error)) {
        tfCommands->clear();
        return false;
    }
    return true;
}

QStringList TfrcFile::highlightCommands(const TfrcFile &before) const
{
    const QList<HighlightRule> now = highlights();
    QStringList gone, added;	// the lines of those turned on
    for (const HighlightRule &r : before.highlights())
        if (r.enabled)
            gone << r.tfrcText;
    for (const HighlightRule &r : now)
        if (r.enabled && !gone.removeOne(r.tfrcText))
            added << r.tfrcText.trimmed();
    QStringList commands;
    for (const QString &line : std::as_const(gone))
        commands << TfDef::purgeCommand(line);
    return commands + added;
}

QStringList TfrcFile::otherLines() const
{
    QSet<int> known;
    for (const HighlightRule &r : highlights())
        known << r.tfrcLine;
    for (const WorldDef &w : worlds())
        known << w.tfrcLine;
    QStringList out;
    for (int i = 0; i < m_lines.size(); ++i) {
        const QString line = m_lines.at(i).trimmed();
        if (!known.contains(i) && !line.isEmpty() && !line.startsWith(QLatin1Char(';')))
            out << line;
    }
    return out;
}

bool TfrcFile::unchanged(const QString &dialog, QString *error) const
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly) || f.readAll() != m_original) {
        *error = QObject::tr("%1 was changed by something else since it was read. "
                             "Open the %2 again to see what it holds now.")
                     .arg(QDir::toNativeSeparators(m_path), dialog);
        return false;
    }
    // the first save makes this one: another QtFugue may have been first
    if (savePath() != m_path && QFileInfo::exists(savePath())) {
        *error = QObject::tr("%1 was made by something else since %2 was read. "
                             "Open the %3 again to see what it holds.")
                     .arg(QDir::toNativeSeparators(savePath()), QDir::toNativeSeparators(m_path), dialog);
        return false;
    }
    return true;
}

bool TfrcFile::write(const QStringList &lines, const QList<bool> &removed, const QStringList &added,
                     QString *error)
{
    QStringList out;
    for (int i = 0; i < lines.size(); ++i)
        if (!removed.at(i))
            out << lines.at(i);
    out << added;
    QString text = out.join(m_eol);
    if (m_finalEol || !added.isEmpty())
        text += m_eol;
    const QByteArray bytes = text.toUtf8();

    const QFile::Permissions perms = QFileInfo(m_path).permissions();
    const QString target = savePath();
    if (target != m_path) {
        // a copy elsewhere: the file read stays as it is, so needs no backup
        if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
            *error = QObject::tr("Couldn't make the folder %1.")
                         .arg(QDir::toNativeSeparators(QFileInfo(target).absolutePath()));
            return false;
        }
        QSaveFile f(target);
        // with the permissions of the file read (it may hold passwords)
        if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(perms)
            || f.write(bytes) != bytes.size() || !f.commit()) {
            *error = QObject::tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(target), f.errorString());
            return false;
        }
        load(target);
        return true;
    }
    // the file as it was, with its permissions (it may hold passwords)
    const QString backup = m_path + QStringLiteral(".qtfugue-backup");
    {
        QSaveFile b(backup);
        if (!b.open(QIODevice::WriteOnly) || !b.setPermissions(perms)
            || b.write(m_original) != m_original.size() || !b.commit()) {
            *error = QObject::tr("Couldn't write the backup %1.").arg(QDir::toNativeSeparators(backup));
            return false;
        }
    }
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(perms)
        || f.write(bytes) != bytes.size() || !f.commit()) {
        *error = QObject::tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(m_path), f.errorString());
        return false;
    }
    load(m_path);
    return true;
}

bool TfrcFile::saveText(const QString &text, QString *error)
{
    QStringList lines = text.split(QLatin1Char('\n'));
    for (QString &l : lines)
        if (l.endsWith(QLatin1Char('\r')))
            l.chop(1);
    const bool finalEol = text.endsWith(QLatin1Char('\n'));
    if (finalEol)
        lines.removeLast();
    if (m_loaded) {
        if (!unchanged(QObject::tr("tfrc editor"), error))
            return false;
        m_finalEol = finalEol;
        return write(lines, QList<bool>(lines.size(), false), QStringList(), error);
    }
    // a new file
    const QString target = savePath();
    if (target.isEmpty()) {
        *error = QObject::tr("There is no tfrc to write to.");
        return false;
    }
    if (QFileInfo::exists(target)) {
        *error = QObject::tr("%1 was made by something else since the tfrc editor opened. "
                             "Open the tfrc editor again to see what it holds.")
                     .arg(QDir::toNativeSeparators(target));
        return false;
    }
    if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
        *error = QObject::tr("Couldn't make the folder %1.")
                     .arg(QDir::toNativeSeparators(QFileInfo(target).absolutePath()));
        return false;
    }
    QString out = lines.join(m_eol);
    if (finalEol)
        out += m_eol;
    const QByteArray bytes = out.toUtf8();
    QSaveFile f(target);
    // owner-only: a tfrc often holds passwords
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || f.write(bytes) != bytes.size() || !f.commit()) {
        *error = QObject::tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(target), f.errorString());
        return false;
    }
    load(target);
    return true;
}

QList<WorldDef> TfrcFile::worlds() const
{
    QList<WorldDef> out;
    for (int i = 0; i < m_lines.size(); ++i) {
        if (m_lines.at(i).endsWith(QLatin1Char('\\'))
            || (i > 0 && m_lines.at(i - 1).endsWith(QLatin1Char('\\'))))
            continue;
        WorldDef w;
        if (TfAddworld::parse(m_lines.at(i), &w)) {
            w.inTfrc = true;
            w.tfrcLine = i;
            out << w;
        }
    }
    return out;
}

bool TfrcFile::saveWorlds(const QList<WorldDef> &worlds, QString *error)
{
    if (!m_loaded) {
        *error = QObject::tr("There is no .tfrc to write to.");
        return false;
    }
    if (!unchanged(QObject::tr("Worlds"), error))
        return false;
    QStringList lines = m_lines;
    QList<bool> removed(lines.size(), false);
    QStringList added;
    bool changed = false;
    const QList<WorldDef> before = this->worlds();
    for (const WorldDef &old : before) {
        const WorldDef *now = nullptr;
        for (const WorldDef &w : worlds)
            if (w.inTfrc && w.tfrcLine == old.tfrcLine)
                now = &w;
        if (!now) {
            removed[old.tfrcLine] = true;
            changed = true;
        } else {
            // the same world, written again: unchanged unless it differs
            WorldDef wanted = *now;
            if (wanted.inPasswordManager)
                wanted.character = wanted.password = QString();
            if (!wanted.sameForTf(old)) {
                lines[old.tfrcLine] = TfAddworld::write(*now, lines.at(old.tfrcLine));
                changed = true;
            }
        }
    }
    for (const WorldDef &w : worlds) {
        if (w.inTfrc && w.tfrcLine < 0) {
            added << TfAddworld::write(w);
            changed = true;
        }
    }
    if (!changed)
        return true;
    return write(lines, removed, added, error);
}
