// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worlddef.h"

#include <QCoreApplication>
#include <QSettings>
#include <QUrl>

bool WorldDef::sameForTf(const WorldDef &o) const
{
    return name == o.name && type == o.type && host == o.host && port == o.port
        && character == o.character && password == o.password && mfile == o.mfile
        && srchost == o.srchost && ssl == o.ssl && noProxy == o.noProxy && echo == o.echo;
}

namespace {

QString tr(const char *s)
{
    return QCoreApplication::translate("Worlds", s);
}

bool isSpace(QChar c)
{
    return c == QLatin1Char(' ') || c == QLatin1Char('\t');
}

bool isQuote(QChar c)
{
    return c == QLatin1Char('"') || c == QLatin1Char('\'') || c == QLatin1Char('`');
}

// tf's quoted strings: \\ and \<quote> are escapes
QString readQuoted(const QString &s, int *i, bool *ok)
{
    const QChar q = s.at(*i);
    QString out;
    for (++*i; *i < s.size(); ++*i) {
        QChar c = s.at(*i);
        if (c == q) {
            ++*i;
            *ok = true;
            return out;
        }
        if (c == QLatin1Char('\\') && *i + 1 < s.size())
            c = s.at(++*i);
        out += c;
    }
    *ok = false;
    return out;
}

// "/name" at the start of a line (after spaces), case ignored; the index
// after it, or -1
int command(const QString &line, const QString &name)
{
    int i = 0;
    while (i < line.size() && isSpace(line.at(i)))
        ++i;
    const QString cmd = QLatin1Char('/') + name;
    if (line.mid(i, cmd.size()).compare(cmd, Qt::CaseInsensitive) != 0)
        return -1;
    i += int(cmd.size());
    if (i < line.size() && !isSpace(line.at(i)) && line.at(i) != QLatin1Char('('))
        return -1;
    return i;
}

void setFlags(WorldDef *w, const QString &flags)
{
    // "f" and "0" are old spellings of "p"
    w->noProxy = flags.contains(QLatin1Char('p')) || flags.contains(QLatin1Char('f'))
        || flags.contains(QLatin1Char('0'));
    w->ssl = flags.contains(QLatin1Char('x'));
    w->echo = flags.contains(QLatin1Char('e'));
}

QString flagString(const WorldDef &w)
{
    return QString(w.noProxy ? QStringLiteral("p") : QString()) + (w.ssl ? QStringLiteral("x") : QString())
        + (w.echo ? QStringLiteral("e") : QString());
}

// /test addworld("name", "type", "host", "port", "char", "pass", "file",
// "flags", "srchost")
bool parseFunction(const QString &line, WorldDef *w)
{
    int i = command(line, QStringLiteral("test"));
    if (i < 0)
        return false;
    while (i < line.size() && isSpace(line.at(i)))
        ++i;
    if (line.mid(i, 9).compare(QLatin1String("addworld("), Qt::CaseInsensitive) != 0)
        return false;
    i += 9;
    QStringList args;
    for (;;) {
        while (i < line.size() && isSpace(line.at(i)))
            ++i;
        if (i >= line.size())
            return false;
        if (line.at(i) == QLatin1Char(')') && args.isEmpty()) {
            ++i;
            break;
        }
        QString value;
        if (isQuote(line.at(i))) {
            bool ok = false;
            value = readQuoted(line, &i, &ok);
            if (!ok)
                return false;
        } else {	// a number, or nothing QtFugue can read
            while (i < line.size() && line.at(i).isDigit())
                value += line.at(i++);
            if (value.isEmpty())
                return false;
        }
        args << value;
        while (i < line.size() && isSpace(line.at(i)))
            ++i;
        if (i < line.size() && line.at(i) == QLatin1Char(',')) {
            ++i;
            continue;
        }
        if (i < line.size() && line.at(i) == QLatin1Char(')')) {
            ++i;
            break;
        }
        return false;
    }
    if (!line.mid(i).trimmed().isEmpty() || args.isEmpty() || args.size() > 9)
        return false;
    while (args.size() < 9)
        args << QString();
    *w = WorldDef();
    w->name = args.at(0);
    w->type = args.at(1);
    w->host = args.at(2);
    w->port = args.at(3);
    w->character = args.at(4);
    w->password = args.at(5);
    w->mfile = args.at(6);
    setFlags(w, args.at(7));
    w->srchost = args.at(8);
    return true;
}

// /addworld [-pxe] [-T<type>] [-s<srchost>] <name> [<char> <pass>] <host> <port> [<file>]
bool parseCommand(const QString &line, WorldDef *w)
{
    int i = command(line, QStringLiteral("addworld"));
    if (i < 0)
        return false;
    *w = WorldDef();
    // options: tf's getopts("pxeT:s:")
    for (;;) {
        while (i < line.size() && isSpace(line.at(i)))
            ++i;
        if (i + 1 >= line.size() || line.at(i) != QLatin1Char('-'))
            break;
        if (line.at(i + 1) == QLatin1Char('-')) {
            i += 2;
            break;
        }
        ++i;
        while (i < line.size() && !isSpace(line.at(i))) {
            const QChar o = line.at(i++);
            if (o == QLatin1Char('p')) {
                w->noProxy = true;
            } else if (o == QLatin1Char('x')) {
                w->ssl = true;
            } else if (o == QLatin1Char('e')) {
                w->echo = true;
            } else if (o == QLatin1Char('T') || o == QLatin1Char('s')) {
                QString value;
                if (i < line.size() && isQuote(line.at(i))) {
                    bool ok = false;
                    value = readQuoted(line, &i, &ok);
                    if (!ok)
                        return false;
                } else {
                    while (i < line.size() && !isSpace(line.at(i)))
                        value += line.at(i++);
                }
                (o == QLatin1Char('T') ? w->type : w->srchost) = value;
                break;
            } else {
                return false;	// not an option /addworld has
            }
        }
    }
    // the words that follow, as tf splits them
    QStringList words;
    while (i < line.size()) {
        while (i < line.size() && isSpace(line.at(i)))
            ++i;
        QString word;
        while (i < line.size() && !isSpace(line.at(i)))
            word += line.at(i++);
        if (!word.isEmpty())
            words << word;
    }
    if (words.isEmpty())
        return false;
    w->name = words.at(0);
    const int n = int(words.size());
    if (w->isDefault()) {	// default [<char> <pass> [<file>]]
        if (n != 1 && n != 3 && n != 4)
            return false;
        w->character = words.value(1);
        w->password = words.value(2);
        w->mfile = words.value(3);
    } else if (n == 1) {
    } else if (n == 3 || n == 4) {	// name host port [file]
        w->host = words.at(1);
        w->port = words.at(2);
        w->mfile = words.value(3);
    } else if (n == 5 || n == 6) {	// name char pass host port [file]
        w->character = words.at(1);
        w->password = words.at(2);
        w->host = words.at(3);
        w->port = words.at(4);
        w->mfile = words.value(5);
    } else {
        return false;
    }
    return true;
}

// a value the command form can hold: no spaces, quotes or leading "-"
bool plainWord(const QString &s)
{
    if (s.isEmpty() || s.startsWith(QLatin1Char('-')))
        return false;
    for (const QChar c : s)
        if (isSpace(c) || isQuote(c) || c == QLatin1Char('\\') || c == QLatin1Char('%'))
            return false;
    return true;
}

// tf's "%q" quoting, in double quotes
QString quoted(const QString &s)
{
    QString out = QStringLiteral("\"");
    for (const QChar c : s) {
        if (c == QLatin1Char('"') || c == QLatin1Char('\\'))
            out += QLatin1Char('\\');
        out += c;
    }
    return out + QLatin1Char('"');
}

QString functionForm(const WorldDef &w, bool credentials)
{
    QStringList args{w.name, w.type, w.host, w.port,
                     credentials ? w.character : QString(), credentials ? w.password : QString(),
                     w.mfile, flagString(w), w.srchost};
    // trailing empty arguments can go, down to name and type
    while (args.size() > 2 && args.last().isEmpty())
        args.removeLast();
    QStringList q;
    for (const QString &a : std::as_const(args))
        q << quoted(a);
    return QStringLiteral("/test addworld(%1)").arg(q.join(QStringLiteral(", ")));
}

QString optionsKey(const QString &name)
{
    return QStringLiteral("worldOptions/")
        + QString::fromLatin1(QUrl::toPercentEncoding(name.toLower()));
}

} // namespace

// ---- TfAddworld ----

bool TfAddworld::parse(const QString &line, WorldDef *world)
{
    if (line.trimmed().endsWith(QLatin1Char('\\')))	// continued: not QtFugue's to edit
        return false;
    return parseCommand(line, world) || parseFunction(line, world);
}

QString TfAddworld::write(const WorldDef &w, const QString &oldLine)
{
    QString indent;
    for (const QChar c : oldLine) {
        if (!isSpace(c))
            break;
        indent += c;
    }
    const bool credentials = !w.inPasswordManager;
    const QString character = credentials ? w.character : QString();
    const QString password = credentials ? w.password : QString();
    // the command form when every value fits it, and the line wasn't
    // written as a function before
    bool plain = command(oldLine, QStringLiteral("test")) < 0;
    for (const QString &v : {w.name, w.host, w.port, w.mfile})
        plain = plain && (v.isEmpty() || plainWord(v));
    plain = plain && (w.type.isEmpty() || plainWord(w.type)) && (w.srchost.isEmpty() || plainWord(w.srchost));
    // tf's command takes a character and password together, or neither
    const bool hasCredentials = !character.isEmpty() || !password.isEmpty();
    if (hasCredentials)
        plain = plain && plainWord(character) && plainWord(password);
    // the host and port together, or neither; a file needs a host
    plain = plain && (w.host.isEmpty() == w.port.isEmpty());
    if (!w.isDefault() && w.host.isEmpty())
        plain = plain && !hasCredentials && w.mfile.isEmpty();
    if (w.isDefault())
        plain = plain && w.host.isEmpty() && (w.mfile.isEmpty() || hasCredentials);
    if (!plain)
        return indent + functionForm(w, credentials);

    QString out = indent + QStringLiteral("/addworld");
    const QString flags = flagString(w);
    if (!flags.isEmpty())
        out += QStringLiteral(" -") + flags;
    if (!w.type.isEmpty())
        out += QStringLiteral(" -T") + w.type;
    if (!w.srchost.isEmpty())
        out += QStringLiteral(" -s") + w.srchost;
    out += QLatin1Char(' ') + w.name;
    if (hasCredentials)
        out += QLatin1Char(' ') + character + QLatin1Char(' ') + password;
    if (!w.host.isEmpty())
        out += QLatin1Char(' ') + w.host + QLatin1Char(' ') + w.port;
    if (!w.mfile.isEmpty())
        out += QLatin1Char(' ') + w.mfile;
    return out;
}

// ---- Worlds ----

QList<WorldDef> Worlds::load(QSettings &s)
{
    QList<WorldDef> worlds;
    const int n = s.beginReadArray(QStringLiteral("worlds"));
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        WorldDef w;
        w.name = s.value(QStringLiteral("name")).toString();
        w.type = s.value(QStringLiteral("type")).toString();
        w.host = s.value(QStringLiteral("host")).toString();
        w.port = s.value(QStringLiteral("port")).toString();
        w.character = s.value(QStringLiteral("character")).toString();
        w.password = s.value(QStringLiteral("password")).toString();
        w.mfile = s.value(QStringLiteral("file")).toString();
        w.srchost = s.value(QStringLiteral("srchost")).toString();
        w.ssl = s.value(QStringLiteral("ssl"), false).toBool();
        w.noProxy = s.value(QStringLiteral("noProxy"), false).toBool();
        w.echo = s.value(QStringLiteral("echo"), false).toBool();
        if (!w.name.isEmpty())
            worlds << w;
    }
    s.endArray();
    loadOptions(s, &worlds);
    return worlds;
}

void Worlds::loadOptions(QSettings &s, QList<WorldDef> *worlds)
{
    for (WorldDef &w : *worlds) {
        const QString key = optionsKey(w.name);
        w.verifyCertificate = s.value(key + QStringLiteral("/verifyCertificate"), false).toBool();
        w.trustedCertificate = s.value(key + QStringLiteral("/trustedCertificate")).toString();
        w.inPasswordManager = s.value(key + QStringLiteral("/passwordManager"), false).toBool();
    }
}

void Worlds::save(QSettings &s, const QList<WorldDef> &worlds)
{
    s.remove(QStringLiteral("worlds"));
    s.beginWriteArray(QStringLiteral("worlds"));
    int i = 0;
    for (const WorldDef &w : worlds) {
        if (w.inTfrc)
            continue;
        s.setArrayIndex(i++);
        s.setValue(QStringLiteral("name"), w.name);
        s.setValue(QStringLiteral("type"), w.type);
        s.setValue(QStringLiteral("host"), w.host);
        s.setValue(QStringLiteral("port"), w.port);
        // in the password manager, they aren't kept here as well
        s.setValue(QStringLiteral("character"), w.inPasswordManager ? QString() : w.character);
        s.setValue(QStringLiteral("password"), w.inPasswordManager ? QString() : w.password);
        s.setValue(QStringLiteral("file"), w.mfile);
        s.setValue(QStringLiteral("srchost"), w.srchost);
        s.setValue(QStringLiteral("ssl"), w.ssl);
        s.setValue(QStringLiteral("noProxy"), w.noProxy);
        s.setValue(QStringLiteral("echo"), w.echo);
    }
    s.endArray();
    // options for every world, the .tfrc's too; none for worlds now gone
    s.remove(QStringLiteral("worldOptions"));
    for (const WorldDef &w : worlds) {
        const QString key = optionsKey(w.name);
        if (w.verifyCertificate)
            s.setValue(key + QStringLiteral("/verifyCertificate"), true);
        if (!w.trustedCertificate.isEmpty())
            s.setValue(key + QStringLiteral("/trustedCertificate"), w.trustedCertificate);
        if (w.inPasswordManager)
            s.setValue(key + QStringLiteral("/passwordManager"), true);
    }
}

QString Worlds::defineCommand(const WorldDef &w)
{
    return functionForm(w, false);
}

QString Worlds::undefineCommand(const QString &name)
{
    return QStringLiteral("/unworld ") + name;
}

QString Worlds::problem(const QList<WorldDef> &worlds, int index)
{
    const WorldDef &w = worlds.at(index);
    if (w.name.isEmpty())
        return tr("The world needs a name.");
    for (const QChar c : w.name)
        if (c.isSpace())
            return tr("A world's name can't have spaces in it.");
    if (w.name.startsWith(QLatin1Char('(')))
        return tr("A world's name can't start with \"(\".");
    for (int i = 0; i < worlds.size(); ++i)
        if (i != index && worlds.at(i).name.compare(w.name, Qt::CaseInsensitive) == 0)
            return tr("Another world is called %1.").arg(worlds.at(i).name);
    if (w.isDefault()) {
        if (!w.host.isEmpty() || !w.port.isEmpty())
            return tr("The default world has no host or port: it gives other worlds the "
                      "character, password and type they leave out.");
        return QString();
    }
    if (w.host.isEmpty() != w.port.isEmpty())
        return tr("Give both the host and the port, or neither (a world with no connection).");
    if (!w.port.isEmpty()) {
        bool number = false;
        const int p = w.port.toInt(&number);
        if (number && (p < 1 || p > 65535))
            return tr("The port must be from 1 to 65535.");
        if (!number && w.port != QLatin1String("telnet"))
            return tr("The port must be a number.");
    }
    return QString();
}

QStringList Worlds::knownTypes()
{
    // the types tf's library has login hooks for
    return {QStringLiteral("tiny"),   QStringLiteral("tiny.muck"), QStringLiteral("tiny.mush"),
            QStringLiteral("tiny.moo"), QStringLiteral("lp"),      QStringLiteral("lpp"),
            QStringLiteral("diku"),   QStringLiteral("aber"),     QStringLiteral("telnet")};
}

QHash<QString, Worlds::Options> Worlds::allOptions(QSettings &s)
{
    QHash<QString, Options> out;
    s.beginGroup(QStringLiteral("worldOptions"));
    const QStringList keys = s.childGroups();
    for (const QString &k : keys) {
        Options o;
        o.verifyCertificate = s.value(k + QStringLiteral("/verifyCertificate"), false).toBool();
        o.trustedCertificate = s.value(k + QStringLiteral("/trustedCertificate")).toString();
        o.inPasswordManager = s.value(k + QStringLiteral("/passwordManager"), false).toBool();
        out.insert(QUrl::fromPercentEncoding(k.toLatin1()), o);
    }
    s.endGroup();
    return out;
}
