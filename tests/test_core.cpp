// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The parts with no window: highlight rules as tf commands, input formats,
// the saved output history.

#include "core/highlightrule.h"
#include "core/inputformat.h"
#include "core/scrollback.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>

class TestCore : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void colorNames();
    void quoting();
    void ruleCommands();
    void ruleProblems();
    void rulesSaved();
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
    QCOMPARE(Highlights::tfQuote(QStringLiteral("(\\S+) pages")), QStringLiteral("'(\\\\S+) pages'"));
    QCOMPARE(Highlights::tfQuote(QStringLiteral("it's")), QStringLiteral("'it\\'s'"));
}

void TestCore::ruleCommands()
{
    HighlightRule a;
    a.pattern = QStringLiteral("^(\\S+) pages, ");
    a.part = 1;
    a.foreground = 12;
    a.bold = true;
    HighlightRule b;
    b.pattern = QStringLiteral("dragon");
    b.caseInsensitive = true;
    b.part = HighlightRule::WholeLine;
    b.foreground = 214;
    b.background = 232;
    b.world = QStringLiteral("alpha");
    HighlightRule off = a;
    off.enabled = false;
    HighlightRule broken = a;
    broken.pattern = QStringLiteral("(unclosed");

    const QStringList cmds = Highlights::tfCommands({a, b, off, broken});
    QCOMPARE(cmds.size(), 3);
    QCOMPARE(cmds.at(0), QStringLiteral("/purge -mglob qtfugue_hl_*"));
    QCOMPARE(cmds.at(1), QStringLiteral("/def -p1004 -F -q -P1BCbrightblue -mregexp "
                                        "-t'^(\\\\S+) pages, ' qtfugue_hl_1"));
    QCOMPARE(cmds.at(2), QStringLiteral("/def -p1003 -F -q -aCrgb530,Cbggray0 -walpha -mregexp "
                                        "-t'(?i)dragon' qtfugue_hl_2"));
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

QTEST_MAIN(TestCore)
#include "test_core.moc"
