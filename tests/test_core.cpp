// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The parts with no window: highlight rules as tf commands, input formats,
// the saved output history.

#include "core/highlightrule.h"
#include "core/inputformat.h"
#include "core/inputhistory.h"
#include "core/links.h"
#include "core/scrollback.h"
#include "core/spellchecker.h"
#include "core/tfrc.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

class TestCore : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void colorNames();
    void quoting();
    void ruleCommands();
    void ruleProblems();
    void tfCase();
    void parseTfrcLine();
    void parseNotHighlights();
    void rewriteTfrcLine();
    void tfrcFileSave();
    void tfrcFileRefusesChanged();
    void rulesSaved();
    void links_data();
    void links();
    void historyBackForward();
    void spellingWords();
    void spellChecker();
    void historySearch();
    void historySaved();
    void compose();
    void longest();
    void historyRoundTrip();
    void historyDamaged();
    void historyTrimmed();
};

void TestCore::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("QtFugueTest"));
    QCoreApplication::setApplicationName(QStringLiteral("QtFugueTest"));
    QDir(Scrollback::directory()).removeRecursively();
    // test_gui shares these folders, and types into tf's own tab
    QDir(InputHistory::directory()).removeRecursively();
    QSettings().clear();
}

void TestCore::colorNames()
{
    QCOMPARE(Highlights::tfColorName(1), QStringLiteral("red"));
    QCOMPARE(Highlights::tfColorName(12), QStringLiteral("brightblue"));
    QCOMPARE(Highlights::tfColorName(16), QStringLiteral("rgb000"));
    QCOMPARE(Highlights::tfColorName(214), QStringLiteral("rgb530"));
    QCOMPARE(Highlights::tfColorName(231), QStringLiteral("rgb555"));
    QCOMPARE(Highlights::tfColorName(232), QStringLiteral("gray0"));
    QCOMPARE(Highlights::tfColorName(255), QStringLiteral("gray23"));
    QVERIFY(Highlights::tfColorName(256).isEmpty());
}

void TestCore::quoting()
{
    // only what tf would misread is escaped
    QCOMPARE(Highlights::tfQuote(QStringLiteral("(\\S+) pages")), QStringLiteral("'(\\S+) pages'"));
    QCOMPARE(Highlights::tfQuote(QStringLiteral("it's")), QStringLiteral("'it\\'s'"));
    // whatever is quoted, tf reads back the same string
    auto tfRead = [](const QString &q) {	// tf's stringliteral()
        QString out;
        for (int i = 1; i < q.size() - 1; ++i) {
            if (q.at(i) == QLatin1Char('\\') && (q.at(i + 1) == q.at(0) || q.at(i + 1) == QLatin1Char('\\')))
                ++i;
            else if (q.at(i) == q.at(0))
                return QStringLiteral("<ended early>");
            out += q.at(i);
        }
        return out;
    };
    for (const char *s : {"a\\\\b", "end\\", "\\'", "''", "\\\\\\", "\\<x\\>", "plain", ""}) {
        const QString str = QString::fromLatin1(s);
        QCOMPARE(tfRead(Highlights::tfQuote(str)), str);
        QCOMPARE(tfRead(Highlights::tfQuote(str, QLatin1Char('"'))), str);
    }
}

void TestCore::ruleCommands()
{
    HighlightRule a;
    a.pattern = QStringLiteral("^(\\S+) pages, ");
    a.part = 1;
    a.foreground = 12;
    a.bold = true;
    a.priority = 5;
    HighlightRule b;
    b.pattern = QStringLiteral("dragon");
    b.caseInsensitive = true;
    b.part = HighlightRule::WholeLine;
    b.foreground = 214;
    b.background = 232;
    b.world = QStringLiteral("alpha");
    b.priority = 3;
    HighlightRule inTfrc = b;	// the .tfrc's rules are defined by the .tfrc
    inTfrc.inTfrc = true;
    HighlightRule off = a;
    off.enabled = false;
    HighlightRule broken = a;
    broken.pattern = QStringLiteral("(unclosed");

    const QStringList cmds = Highlights::tfCommands({a, b, off, broken, inTfrc});
    QCOMPARE(cmds.size(), 3);
    QCOMPARE(cmds.at(0), QStringLiteral("/purge -mglob qtfugue_hl_*"));
    // tf ignores case in a pattern without capitals: "(?-i)" keeps case here
    QCOMPARE(cmds.at(1), QStringLiteral("/def -p5 -F -q -P1BCbrightblue -mregexp "
                                        "-t'(?-i)^(\\S+) pages, ' qtfugue_hl_1"));
    QCOMPARE(cmds.at(2), QStringLiteral("/def -p3 -F -q -aCrgb530,Cbggray0 -walpha -mregexp "
                                        "-t'dragon' qtfugue_hl_2"));
}

void TestCore::ruleProblems()
{
    HighlightRule r;
    QVERIFY(!r.problem().isEmpty());	// empty pattern
    r.pattern = QStringLiteral("a(b)");
    QVERIFY(!r.problem().isEmpty());	// no style
    r.underline = true;
    QVERIFY(r.problem().isEmpty());
    r.part = 2;
    QVERIFY(r.problem().contains(QLatin1String("group 2")));
    r.part = 1;
    r.world = QStringLiteral("two words");
    QVERIFY(!r.problem().isEmpty());
}

void TestCore::tfCase()
{
    using Highlights::tfRegex;
    QVERIFY(tfRegex(QStringLiteral("bob")).match(QStringLiteral("BOB")).hasMatch());
    QVERIFY(!tfRegex(QStringLiteral("Bob")).match(QStringLiteral("bob")).hasMatch());
    QVERIFY(!tfRegex(QStringLiteral("(?-i)bob")).match(QStringLiteral("BOB")).hasMatch());
    QVERIFY(tfRegex(QStringLiteral("(?i)Bob")).match(QStringLiteral("bob")).hasMatch());
    QVERIFY(!Highlights::tfCaseSensitive(QStringLiteral("\\S+ \\W")));	// escapes don't count
    HighlightRule r;
    r.pattern = QStringLiteral("Bob");
    r.caseInsensitive = true;
    QCOMPARE(r.effectivePattern(), QStringLiteral("(?i)Bob"));
    r.pattern = QStringLiteral("bob");
    QCOMPARE(r.effectivePattern(), QStringLiteral("bob"));
    r.caseInsensitive = false;
    QCOMPARE(r.effectivePattern(), QStringLiteral("(?-i)bob"));
    r.pattern = QStringLiteral("^\\d+$");	// no letters: nothing to add
    QCOMPARE(r.effectivePattern(), QStringLiteral("^\\d+$"));
}

// the line from the user's request
static const char *const CINFO = "/def -p2 -F -P0Cmagenta -mregexp -t'\\<\\S+ cinfo\\'s you\\>'";

void TestCore::parseTfrcLine()
{
    HighlightRule r;
    QVERIFY(TfDef::parseHighlight(QString::fromLatin1(CINFO), &r));
    QCOMPARE(r.pattern, QStringLiteral("\\<\\S+ cinfo's you\\>"));	// tf's unescaping
    QCOMPARE(r.priority, 2);
    QCOMPARE(r.part, 0);
    QCOMPARE(r.foreground, 5);	// magenta
    QCOMPARE(r.background, -1);
    QVERIFY(r.caseInsensitive);	// no capitals: tf ignores case
    QVERIFY(r.enabled);
    QVERIFY(r.inTfrc);
    QVERIFY(r.problem().isEmpty());
    QVERIFY(Highlights::tfRegex(r.effectivePattern()).match(QStringLiteral("<Bob cinfo's you>")).hasMatch());

    QVERIFY(TfDef::parseHighlight(QStringLiteral("/def -p1 -F -P2BuCrgb530,Cbggray3 -wtaps -mregexp "
                                                 "-t\"(\\w+) (\\w+)\" hl_two ="), &r));
    QCOMPARE(r.part, 2);
    QVERIFY(r.bold && r.underline);
    QCOMPARE(r.foreground, 214);
    QCOMPARE(r.background, 235);
    QCOMPARE(r.world, QStringLiteral("taps"));
    QVERIFY(TfDef::parseHighlight(QStringLiteral(";/def -aCred -mregexp -t'x'"), &r));
    QVERIFY(!r.enabled);
    QCOMPARE(r.part, int(HighlightRule::WholeLine));
    QCOMPARE(r.priority, 10);	// no -p: QtFugue's default, and tf's is 1... see rewrite
    QVERIFY(TfDef::parseHighlight(QStringLiteral("/def -mregexp -P0Cred -t'(?i)Bob'"), &r));
    QVERIFY(r.caseInsensitive);
    QCOMPARE(r.pattern, QStringLiteral("Bob"));
}

void TestCore::parseNotHighlights()
{
    HighlightRule r;
    const char *const others[] = {
        "/def -mregexp -t'x' -P0Cred hl = /echo hi",	// a body
        "/def -mglob -t'x*' -P0Cred",			// not a regexp
        "/def -t'x' -P0Cred",				// %matching decides: unknown
        "/def -mregexp -t'x' -P0hCred",			// h: tf's hilite attribute
        "/def -mregexp -t'x' -P0Cnosuchcolour",
        "/def -mregexp -t'x' -agCred",			// a gag
        "/def -mregexp -t'x' -n1 -P0Cred",		// fires once
        "/def -mregexp -P0Cred",			// no trigger
        "/def -mregexp -t'x' foo",			// no attributes
        "/def -mregexp -t'unclosed -P0Cred",
        "/addworld x y 1",
        "; a comment",
    };
    for (const char *line : others)
        QVERIFY2(!TfDef::parseHighlight(QString::fromLatin1(line), &r), line);
}

void TestCore::rewriteTfrcLine()
{
    const QString cinfo = QString::fromLatin1(CINFO);
    HighlightRule r;
    QVERIFY(TfDef::parseHighlight(cinfo, &r));
    QCOMPARE(TfDef::rewrite(cinfo, r), cinfo);	// unchanged: byte for byte
    r.foreground = 1;
    QCOMPARE(TfDef::rewrite(cinfo, r),
             QStringLiteral("/def -p2 -F -P0Cred -mregexp -t'\\<\\S+ cinfo\\'s you\\>'"));
    r.part = HighlightRule::WholeLine;
    r.bold = true;
    r.world = QStringLiteral("taps");
    r.priority = 7;
    r.enabled = false;
    QCOMPARE(TfDef::rewrite(cinfo, r),
             QStringLiteral(";/def -p7 -F -aBCred -mregexp -wtaps -t'\\<\\S+ cinfo\\'s you\\>'"));
    // a name, a quote style and an -w kept; -w removed when cleared
    const QString named = QStringLiteral("/def -wtaps -mregexp -P1Cgreen -t\"^(\\w+) says\" hl_says");
    QVERIFY(TfDef::parseHighlight(named, &r));
    r.world.clear();
    r.foreground = 2;
    r.bold = true;
    QCOMPARE(TfDef::rewrite(named, r),
             QStringLiteral("/def -p10 -mregexp -P1BCgreen -t\"^(\\w+) says\" hl_says"));
    // the trigger as tf holds it, removed exactly
    QCOMPARE(TfDef::purgeCommand(cinfo),
             QStringLiteral("/purge -msimple -p2 -F -t'\\<\\S+ cinfo\\'s you\\>'"));
    // a new rule
    HighlightRule n;
    n.pattern = QStringLiteral("Bob");
    n.caseInsensitive = true;
    n.foreground = 9;
    QCOMPARE(TfDef::rewrite(QString(), n), QStringLiteral("/def -p10 -F -P0Cbrightred -mregexp -t'(?i)Bob'"));
}

static QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void TestCore::tfrcFileSave()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral(".tfrc"));
    const QByteArray original =
        "; my config\r\n"
        "/addworld -Tlp.tiny taps example.org 2069 secret\r\n"
        "/def -p2 -F -P0Cmagenta -mregexp -t'\\<\\S+ cinfo\\'s you\\>'\r\n"
        "/def -p3 -F -P0Cgreen -mregexp -t'^You sense' \\\r\n"	// continued: left alone
        "   hl_sense\r\n"
        "/def -p1 -F -aCred -mregexp -t'^\\[OOC\\]'\r\n"
        "/load stdlib.tf\r\n";
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(original);
    }
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);

    TfrcFile tfrc;
    QVERIFY(tfrc.load(path));
    QList<HighlightRule> rules = tfrc.highlights();
    QCOMPARE(rules.size(), 2);	// cinfo and OOC
    QCOMPARE(rules.at(0).tfrcLine, 2);
    QCOMPARE(rules.at(1).tfrcLine, 5);

    QStringList cmds;
    QString error;
    QVERIFY(tfrc.save(rules, &cmds, &error));	// nothing changed: nothing written
    QVERIFY(cmds.isEmpty());
    QVERIFY(!QFile::exists(path + QStringLiteral(".qtfugue-backup")));

    rules[0].foreground = 1;	// cinfo: red
    rules.removeAt(1);		// OOC: gone
    HighlightRule added;
    added.pattern = QStringLiteral("dragon");
    added.caseInsensitive = true;
    added.foreground = 3;
    added.inTfrc = true;
    rules << added;
    QVERIFY2(tfrc.save(rules, &cmds, &error), qPrintable(error));
    QCOMPARE(readAll(path),
             QByteArray("; my config\r\n"
                        "/addworld -Tlp.tiny taps example.org 2069 secret\r\n"
                        "/def -p2 -F -P0Cred -mregexp -t'\\<\\S+ cinfo\\'s you\\>'\r\n"
                        "/def -p3 -F -P0Cgreen -mregexp -t'^You sense' \\\r\n"
                        "   hl_sense\r\n"
                        "/load stdlib.tf\r\n"
                        "/def -p10 -F -P0Cyellow -mregexp -t'dragon'\r\n"));
    QCOMPARE(cmds, QStringList({
        QStringLiteral("/purge -msimple -p2 -F -t'\\<\\S+ cinfo\\'s you\\>'"),
        QStringLiteral("/def -p2 -F -P0Cred -mregexp -t'\\<\\S+ cinfo\\'s you\\>'"),
        QStringLiteral("/purge -msimple -p1 -F -t'^\\[OOC\\]'"),
        QStringLiteral("/def -p10 -F -P0Cyellow -mregexp -t'dragon'"),
    }));
    // the backup is the file as it was, as private as it was
    const QString backup = path + QStringLiteral(".qtfugue-backup");
    QCOMPARE(readAll(backup), original);
    const auto priv = QFile::ReadOwner | QFile::WriteOwner;
    QCOMPARE(QFile::permissions(path) & (priv | QFile::ReadGroup | QFile::ReadOther), priv);
    QCOMPARE(QFile::permissions(backup) & (priv | QFile::ReadGroup | QFile::ReadOther), priv);

    // after saving, the lines are where the file has them now
    rules = tfrc.highlights();
    QCOMPARE(rules.size(), 2);
    QCOMPARE(rules.at(1).tfrcLine, 6);
    rules[1].enabled = false;	// turning one off comments it out
    QVERIFY(tfrc.save(rules, &cmds, &error));
    QVERIFY(readAll(path).endsWith(";/def -p10 -F -P0Cyellow -mregexp -t'dragon'\r\n"));
    QCOMPARE(cmds, QStringList({QStringLiteral("/purge -msimple -p10 -F -t'dragon'")}));
}

void TestCore::tfrcFileRefusesChanged()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("tfrc"));
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("/def -p2 -F -P0Cmagenta -mregexp -t'x'\n");
    }
    TfrcFile tfrc;
    QVERIFY(tfrc.load(path));
    QList<HighlightRule> rules = tfrc.highlights();
    {
        QFile f(path);	// someone edits it meanwhile
        QVERIFY(f.open(QIODevice::Append));
        f.write("/def -p1 -F -P0Cred -mregexp -t'y'\n");
    }
    rules[0].foreground = 1;
    QStringList cmds;
    QString error;
    QVERIFY(!tfrc.save(rules, &cmds, &error));
    QVERIFY(error.contains(QLatin1String("changed")));
    QVERIFY(cmds.isEmpty());
    QVERIFY(readAll(path).contains("Cmagenta"));	// untouched
    QVERIFY(!QFile::exists(path + QStringLiteral(".qtfugue-backup")));
}

void TestCore::rulesSaved()
{
    HighlightRule r;
    r.pattern = QStringLiteral("x+");
    r.foreground = 200;
    r.part = 3;
    r.world = QStringLiteral("beta");
    {
        QSettings s;
        Highlights::save(s, {r, r});
    }
    QSettings s;
    const auto back = Highlights::load(s);
    QCOMPARE(back.size(), 2);
    QVERIFY(back.at(1) == r);
}

void TestCore::links_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QStringList>("found");	// the text of each link
    QTest::addColumn<QStringList>("urls");
    const QString a = QStringLiteral("https://drgndreams.blob.core.windows.net/shean/q/shean%20q%20security.jpg");
    const QString b = QStringLiteral("https://drgndreams.blob.core.windows.net/shean/q/q.jpg");
    // the two from the user's screenshot
    QTest::newRow("space before )") << QStringLiteral("    (crappy ai pic of security uniform: %1 )").arg(a)
                                    << QStringList{a} << QStringList{a};
    QTest::newRow("words after") << QStringLiteral("    (crappy ai pic with no uniform: %1 legs too long").arg(b)
                                 << QStringList{b} << QStringList{b};
    QTest::newRow("sentence end") << QStringLiteral("See http://example.org/page.")
                                  << QStringList{QStringLiteral("http://example.org/page")}
                                  << QStringList{QStringLiteral("http://example.org/page")};
    QTest::newRow("in brackets") << QStringLiteral("(see https://example.org/x)")
                                 << QStringList{QStringLiteral("https://example.org/x")}
                                 << QStringList{QStringLiteral("https://example.org/x")};
    QTest::newRow("its own brackets") << QStringLiteral("(https://en.wikipedia.org/wiki/Fugue_(music)).")
                                      << QStringList{QStringLiteral("https://en.wikipedia.org/wiki/Fugue_(music)")}
                                      << QStringList{QStringLiteral("https://en.wikipedia.org/wiki/Fugue_(music)")};
    QTest::newRow("angle brackets") << QStringLiteral("<https://example.org/a?b=1&c=2>")
                                    << QStringList{QStringLiteral("https://example.org/a?b=1&c=2")}
                                    << QStringList{QStringLiteral("https://example.org/a?b=1&c=2")};
    QTest::newRow("www") << QStringLiteral("Go to www.example.com, then HTTPS://EXAMPLE.NET/X")
                         << QStringList{QStringLiteral("www.example.com"), QStringLiteral("HTTPS://EXAMPLE.NET/X")}
                         << QStringList{QStringLiteral("http://www.example.com"), QStringLiteral("https://example.net/X")};
    QTest::newRow("quoted") << QStringLiteral("page \"https://example.org/\"")
                            << QStringList{QStringLiteral("https://example.org/")}
                            << QStringList{QStringLiteral("https://example.org/")};
    QTest::newRow("not links") << QStringLiteral("https:// and www. and ftp://x.org and file:///etc/passwd "
                                                 "and javascript:alert(1) and a@www.x.org and wwwx.org")
                               << QStringList{} << QStringList{};
}

void TestCore::links()
{
    QFETCH(QString, line);
    QFETCH(QStringList, found);
    QFETCH(QStringList, urls);
    const auto got = Links::find(line);
    QStringList texts, gotUrls;
    for (const auto &l : got) {
        texts << line.mid(l.start, l.length);
        gotUrls << l.url.toString(QUrl::FullyEncoded);
    }
    QCOMPARE(texts, found);
    QCOMPARE(gotUrls, urls);
}

void TestCore::historyBackForward()
{
    InputHistory h;
    for (const char *l : {"look", "north", "north", "", "say hi"})
        h.add(QString::fromLatin1(l));
    QCOMPARE(h.lines(), QStringList({"look", "north", "say hi"}));	// no repeats or blanks
    QString got;
    QVERIFY(!h.forward(&got));	// nothing newer than what's being typed
    QVERIFY(h.back(QStringLiteral("half-typ"), &got));
    QCOMPARE(got, QStringLiteral("say hi"));
    QVERIFY(h.back(got, &got));
    QCOMPARE(got, QStringLiteral("north"));
    QVERIFY(h.back(got, &got));
    QCOMPARE(got, QStringLiteral("look"));
    QVERIFY(!h.back(got, &got));	// the oldest
    QVERIFY(h.forward(&got));
    QCOMPARE(got, QStringLiteral("north"));
    QVERIFY(h.forward(&got));
    QVERIFY(h.forward(&got));
    QCOMPARE(got, QStringLiteral("half-typ"));	// back to what was being typed
    QVERIFY(!h.browsing());
    // sending a line starts again from the newest
    QVERIFY(h.back(QString(), &got));
    h.add(QStringLiteral("say hi"));
    QVERIFY(h.back(QString(), &got));
    QCOMPARE(got, QStringLiteral("say hi"));
}

void TestCore::historySearch()
{
    InputHistory h;
    for (const char *l : {"page Bob=hi", "look", "page Ann=yo", "page Bob=hi again", "north"})
        h.add(QString::fromLatin1(l));
    QString got;
    QVERIFY(h.searchBack(QStringLiteral("page"), QStringLiteral("page"), &got));
    QCOMPARE(got, QStringLiteral("page Bob=hi again"));
    QVERIFY(h.searchBack(QStringLiteral("page"), got, &got));
    QCOMPARE(got, QStringLiteral("page Ann=yo"));
    QVERIFY(h.searchBack(QStringLiteral("page"), got, &got));
    QCOMPARE(got, QStringLiteral("page Bob=hi"));
    QVERIFY(!h.searchBack(QStringLiteral("page"), got, &got));
    QVERIFY(h.searchForward(QStringLiteral("page"), &got));
    QCOMPARE(got, QStringLiteral("page Ann=yo"));
    QVERIFY(h.searchForward(QStringLiteral("page"), &got));
    QVERIFY(h.searchForward(QStringLiteral("page"), &got));
    QCOMPARE(got, QStringLiteral("page"));	// what was typed
    QVERIFY(!h.searchBack(QStringLiteral("xyz"), QString(), &got));
}

void TestCore::historySaved()
{
    QString file;
    {
        InputHistory h(QStringLiteral("Taps"), true);
        h.add(QStringLiteral("connect me"));
        h.add(QStringLiteral("two\nlines"));
        file = h.fileName();
        for (int i = 0; i < InputHistory::Max + 10; ++i)
            h.add(QStringLiteral("line %1").arg(i));
    }
    InputHistory again(QStringLiteral("taps"), true);	// names ignore case
    QCOMPARE(again.lines().size(), InputHistory::Max);
    QCOMPARE(again.lines().last(), QStringLiteral("line %1").arg(InputHistory::Max + 9));
    const auto perms = QFile::permissions(file);
    QVERIFY(!(perms & (QFile::ReadGroup | QFile::ReadOther)));	// private
    InputHistory other(QStringLiteral("elsewhere"), true);
    QVERIFY(other.lines().isEmpty());
    InputHistory tf(QString(), true);	// tf's own tab has one too
    tf.add(QStringLiteral("/help"));
    QCOMPARE(InputHistory(QString(), true).lines(), QStringList{QStringLiteral("/help")});
}

void TestCore::compose()
{
    InputFormats f;
    QCOMPARE(f.compose(InputFormats::Command, QString(), QStringLiteral("look")), QStringLiteral("look"));
    QCOMPARE(f.compose(InputFormats::Say, QString(), QStringLiteral("Hello")), QStringLiteral("\"Hello"));
    QCOMPARE(f.compose(InputFormats::Whisper, QStringLiteral(" Bob "), QStringLiteral("psst")),
             QStringLiteral("whisper Bob=psst"));
    QCOMPARE(f.compose(InputFormats::Page, QStringLiteral("Alice"), QStringLiteral("hi {to}")),
             QStringLiteral("page Alice=hi {to}"));
    QCOMPARE(f.compose(InputFormats::Spoof, QString(), QStringLiteral("A wind blows.")),
             QStringLiteral("spoof A wind blows."));
    // tf commands are never wrapped
    QCOMPARE(f.compose(InputFormats::Say, QString(), QStringLiteral("/dc")), QStringLiteral("/dc"));
    f.spoof = QStringLiteral("@emit {text}");
    QCOMPARE(f.compose(InputFormats::Spoof, QString(), QStringLiteral("x")), QStringLiteral("@emit x"));

    QSettings s;
    f.limit = 2000;
    f.save(s);
    QVERIFY(InputFormats::load(s) == f);
}

void TestCore::longest()
{
    InputFormats f;
    QCOMPARE(f.longestLine(InputFormats::Page, QStringLiteral("Bob"), QStringLiteral("hi")), 11);	// "page Bob=hi"
    QCOMPARE(f.longestLine(InputFormats::Say, QString(), QStringLiteral("a\nabcd\nab")), 5);
    QCOMPARE(f.longestLine(InputFormats::Command, QString(), QStringLiteral("é")), 2);	// bytes
}

static StyledLine line(const char *text, quint32 attr = 0)
{
    StyledLine l;
    l.text = text;
    if (attr) {
        l.attrs.fill(0, int(l.text.size()));
        l.attrs[0] = attr;
    }
    return l;
}

void TestCore::historyRoundTrip()
{
    {
        Scrollback h(QStringLiteral("My World"));
        h.append(line("first", 0x4));
        h.append(line("second"));
    }
    QVERIFY(Scrollback::savedWorlds().contains(QStringLiteral("My World")));
    Scrollback h(QStringLiteral("my world"));	// names ignore case, as in tf
    const auto got = h.load(100);
    QCOMPARE(got.lines.size(), 2);
    QCOMPARE(got.lines.at(0).text, QByteArray("first"));
    QCOMPARE(got.lines.at(0).attrAt(0), 0x4u);
    QCOMPARE(got.lines.at(0).attrAt(1), 0u);
    QCOMPARE(got.lines.at(1).text, QByteArray("second"));
    QVERIFY(got.last.isValid());
    h.append(line("third"));
    QCOMPARE(Scrollback(QStringLiteral("My World")).load(100).lines.size(), 3);
    h.clear();
    QCOMPARE(Scrollback(QStringLiteral("My World")).load(100).lines.size(), 0);
}

void TestCore::historyDamaged()
{
    QString path;
    {
        Scrollback h(QStringLiteral("crashy"));
        h.append(line("kept 1"));
        h.append(line("kept 2"));
        path = h.fileName();
    }
    {
        QFile f(path);	// a record cut short, as by a crash
        QVERIFY(f.open(QIODevice::Append));
        f.write("\0\0\0\0\1", 5);
    }
    Scrollback h(QStringLiteral("crashy"));
    QCOMPARE(h.load(100).lines.size(), 2);
    h.append(line("after"));	// the file was repaired, so this reads back
    const auto got = Scrollback(QStringLiteral("crashy")).load(100);
    QCOMPARE(got.lines.size(), 3);
    QCOMPARE(got.lines.last().text, QByteArray("after"));
}

void TestCore::historyTrimmed()
{
    QString path;
    {
        Scrollback h(QStringLiteral("long"));
        for (int i = 0; i < 50; ++i)
            h.append(line(QByteArray::number(i).constData()));
        path = h.fileName();
    }
    const qint64 before = QFileInfo(path).size();
    const auto got = Scrollback(QStringLiteral("long")).load(10);
    QCOMPARE(got.lines.size(), 10);
    QCOMPARE(got.lines.first().text, QByteArray("40"));
    QVERIFY(QFileInfo(path).size() < before / 2);
}

void TestCore::spellingWords()
{
    auto texts = [](const QString &s) {
        QStringList out;
        for (const auto &w : SpellChecker::words(s))
            out << w.text;
        return out;
    };
    // not tf commands, links, or words with digits; quotes round a word go
    QCOMPARE(texts(QStringLiteral("/say helo")), QStringList());
    QCOMPARE(texts(QStringLiteral("see http://exampel.org now, 3rd 'quoted'")),
             (QStringList{QStringLiteral("see"), QStringLiteral("now"), QStringLiteral("quoted")}));
    // positions count across lines; a command line in the middle is skipped
    const auto w = SpellChecker::words(QStringLiteral("ab\n/x y\ncd"));
    QCOMPARE(w.size(), 2);
    QCOMPARE(w.at(1).start, 8);
}

// A dictionary of a few words, written as Hunspell reads them.
static void writeDictionary(const QString &dir, const QString &lang, const QStringList &words)
{
    QFile aff(dir + QLatin1Char('/') + lang + QStringLiteral(".aff"));
    QVERIFY(aff.open(QIODevice::WriteOnly));
    aff.write("SET UTF-8\nTRY esianrtolcdugmphbyfvkwz\n");
    QFile dic(dir + QLatin1Char('/') + lang + QStringLiteral(".dic"));
    QVERIFY(dic.open(QIODevice::WriteOnly));
    dic.write(QByteArray::number(words.size()) + '\n' + words.join(QLatin1Char('\n')).toUtf8() + '\n');
}

void TestCore::spellChecker()
{
    if (!SpellChecker::builtIn())
        QSKIP("built without Hunspell");
    QTemporaryDir dir;
    writeDictionary(dir.path(), QStringLiteral("tt_TT"),
                    {QStringLiteral("hello"), QStringLiteral("world"), QStringLiteral("café")});
    qputenv("DICPATH", QFile::encodeName(dir.path()));
    QFile::remove(SpellChecker::personalDictionaryPath());
    QVERIFY(SpellChecker::availableLanguages().contains(QStringLiteral("tt_TT")));

    SpellChecker spell;
    QVERIFY(spell.load(QStringLiteral("tt_TT")));
    QCOMPARE(spell.language(), QStringLiteral("tt_TT"));
    QVERIFY(spell.check(QStringLiteral("hello")));
    QVERIFY(spell.check(QStringLiteral("café")));
    QVERIFY(!spell.check(QStringLiteral("helo")));
    QVERIFY(spell.suggest(QStringLiteral("helo")).contains(QStringLiteral("hello")));
    const auto bad = spell.misspelled(QStringLiteral("hello wrold"));
    QCOMPARE(bad.size(), 1);
    QCOMPARE(bad.at(0).start, 6);

    // ignored until QtFugue closes; added for good
    spell.ignore(QStringLiteral("wrold"));
    QVERIFY(spell.check(QStringLiteral("wrold")));
    spell.addToDictionary(QStringLiteral("qtfugue"));
    QVERIFY(spell.check(QStringLiteral("qtfugue")));
    SpellChecker again;
    QVERIFY(again.load(QStringLiteral("tt_TT")));
    QVERIFY(again.check(QStringLiteral("qtfugue")));
    QVERIFY(!again.check(QStringLiteral("wrold")));
    qunsetenv("DICPATH");
    QFile::remove(SpellChecker::personalDictionaryPath());
}

QTEST_MAIN(TestCore)
#include "test_core.moc"
