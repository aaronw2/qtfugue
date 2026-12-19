// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// End-to-end test of tf's engine through the Qt bridge, against a fake MUD
// server on 127.0.0.1.  tf's engine is a singleton, so everything runs in one
// test function, step by step.

#include "core/highlightrule.h"
#include "core/watchfor.h"
#include "attrbits.h"
#include "core/tfrc.h"
#include "engine/engine.h"

#include <climits>

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QFile>
#include <QTemporaryDir>
#include <QTime>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

namespace {
// a self-signed certificate for 127.0.0.1, for a TLS server in the test
const char TestCertificate[] =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDHDCCAgSgAwIBAgIUa07XEU1ZsRN9K1Z8x9dLrInQVHUwDQYJKoZIhvcNAQEL\n"
    "BQAwFDESMBAGA1UEAwwJMTI3LjAuMC4xMCAXDTI2MTIxODAzMzAxN1oYDzIxMjYx\n"
    "MTI0MDMzMDE3WjAUMRIwEAYDVQQDDAkxMjcuMC4wLjEwggEiMA0GCSqGSIb3DQEB\n"
    "AQUAA4IBDwAwggEKAoIBAQDXIMYxzUclgPStr3St5kb6FeGQfE0VClZHjWXsPlTG\n"
    "Klc4g9bm5A4IwjluR/B32/L0pNNBNeBGXJLncMNVqnf5DBbLWUXBh02mGKanDXrN\n"
    "29UtHRB0/N1+iuL9EL2Gafo2PPcKYP49/UUiNeY6KKZVPp93JxEVmdzTWqLAHHv8\n"
    "J4E23P10Ew+etTaMqShUSxBxkABGMdHvyJKrZqMFRGdkYuau04sYeQmASiVk6K+b\n"
    "RpJTwvdDPcBMum83V9bOnCijwovT9W2mbWyXhJLPNmlHocFfFr76cK2mSSKWoLP/\n"
    "XExT4A1g3FMiRWYRxXQ5cPLLfC/z6GLDH9q/Bq5uMXSXAgMBAAGjZDBiMB0GA1Ud\n"
    "DgQWBBStZS0qrqT+CrFKJJMNEocKFhJFaDAfBgNVHSMEGDAWgBStZS0qrqT+CrFK\n"
    "JJMNEocKFhJFaDAPBgNVHRMBAf8EBTADAQH/MA8GA1UdEQQIMAaHBH8AAAEwDQYJ\n"
    "KoZIhvcNAQELBQADggEBAJr7edNFtHwlt8VTYnykYWhtGGAnJlQYYf2j2Tsmv/lv\n"
    "lVKYPhupkVt0TvdWgQx83OOpu/7Kt9V/qEQr3qlBPfvWlFIXzl2UQ8ue0xc7Ebng\n"
    "1veZoTyRVGrd7HeMU8xAyCY4vycXC+G9eQYQxqmRQx6W5Mqtmwg2lgQQuKR2aHOa\n"
    "wSpxeXBh53NpwKdTZuUpgil+yv3gEvzAr35V+lby6nWUL4Ld/9El9tVa1xtJJFP2\n"
    "9bMvUp6vw25zHK5D7cTRXtKiTZVgoqofUMU6xOVAfxYGImkSnbOHPKEFP5XL2jsa\n"
    "85Ry1NfFXXQ/CfaAilHAa5QdjILm92ZrYW8rlBDuC8g=\n"
    "-----END CERTIFICATE-----\n";
const char TestKey[] =
    "-----BEGIN PRIVATE KEY-----\n"
    "MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDXIMYxzUclgPSt\n"
    "r3St5kb6FeGQfE0VClZHjWXsPlTGKlc4g9bm5A4IwjluR/B32/L0pNNBNeBGXJLn\n"
    "cMNVqnf5DBbLWUXBh02mGKanDXrN29UtHRB0/N1+iuL9EL2Gafo2PPcKYP49/UUi\n"
    "NeY6KKZVPp93JxEVmdzTWqLAHHv8J4E23P10Ew+etTaMqShUSxBxkABGMdHvyJKr\n"
    "ZqMFRGdkYuau04sYeQmASiVk6K+bRpJTwvdDPcBMum83V9bOnCijwovT9W2mbWyX\n"
    "hJLPNmlHocFfFr76cK2mSSKWoLP/XExT4A1g3FMiRWYRxXQ5cPLLfC/z6GLDH9q/\n"
    "Bq5uMXSXAgMBAAECggEAIrfC1Im06CwKELempGPr43NBjlBJHlKnPu/mWXxrsPln\n"
    "TxMTzPpT+3zgyNfqSmWgLXQmNblsot5QxPIRTBNxPiuByDp1g/iCgwIqbv5BadSG\n"
    "8DtnCwI9+qyOWlnnxDf5LeSj17R0g2uKyy0YpR0nTs2G7bNL0gkdNqzDZC6Uocow\n"
    "lGbp89imfmU0t0rbAD/C08ozy0mnUveiIynuBa7WvoI4h8irEP9PfvKuo3eqETRv\n"
    "sSE/jia1sGSSjS/5ra+3pXwpKD4m8AJ9JQtPuS94TfNozWIOmJfDOvq2M0qT6JFb\n"
    "k6eyo+dTqiK3+N+mX5pcrWhPeCZsOiEvM7NZBoQ9TQKBgQDsBCrB7ZwUm7JydRDY\n"
    "T3q9z21cMm7sVzz5YcBg+1XB1mbkSY67jvT0lc9t8ZuMyXsXBn/Y9GL+E2/v0ny0\n"
    "UIRPm2ENDfCTzTKIlQ7T9rM2J/SqXm3//1SAK06JCpyMNGCozRoNmvd7bQvzFqCC\n"
    "dUzQE5Qyz9cmC6ZbasJOGXRNbQKBgQDpV9adlXsyLEZaykJwjBlbu6iJ7KLGTvn4\n"
    "IFGGdmV7IK1hN4239Tehsh1YYhi7cd81/YWE7QZzrWgBH9X+l9yJ16x6RhcSmrxL\n"
    "/eX//hXhPdFatTeBWjOG+7Az3QKdFbuBUzYCyLbswTVhUlByOdrDwdeti4U6hmCx\n"
    "FaLwLqibkwKBgQDWvIPapkHYTkDx+qk05jua71tlA04BIu6LR/EtTAAeuOAs3PBM\n"
    "nikpUBTGx4jrc3XW4Ub5MoHPAghaf3yO4qM/evO2WPSGxbAwrM4s9MzhfUESsZAL\n"
    "11getUhjT5BX0GARtWr67gA2AGVa6z9m8yrMNsQj5w6twvO9QUlAndA/kQKBgG/H\n"
    "/2zAJiMz6IQnrkpCIwe5zxQ7gwKi5MaDnOpgH18rmUMgHMjKNNtF+x7S52wsMbSo\n"
    "fWTfMx8JK/CV8qqizyhNZDezCeyEqb1xpNPMQWkEdx0QAMX7kwGP4qoFrvHXblqW\n"
    "pSISSucB63NyvkzqAC2U16AwXSNbKkjKx6Jth6H3AoGAKBUyLon3z3nOqqqoLPkz\n"
    "uhNm2zliPl5WGPXfUzuiPZdDJR2zX2Wqhiid0ptFTq05CS0ZPp6hieGeA5GQB48k\n"
    "i5JIqp/a3ITCOZHHa+wOlLB8OXAXfubMnLj73CQzWyf5wIhVDDu9nj8IU0kztqGH\n"
    "5cDXUIUfCVkmfplUmFWWY4U=\n"
    "-----END PRIVATE KEY-----\n";

quint64 fg(int color) { return fgcolor2attr(color); }

struct Received {
    QString world;
    StyledLine line;
};
} // namespace

class TestEngine : public QObject {
    Q_OBJECT
private slots:
    void session();

private:
    bool waitForLine(const QString &world, const QString &text, int timeoutMs = 5000);
    const Received *findLine(const QString &world, const QString &text) const;
    QByteArray readFromClient(QTcpSocket *client, const QByteArray &until, int timeoutMs = 5000);

    QList<Received> m_lines;
};

const Received *TestEngine::findLine(const QString &world, const QString &text) const
{
    for (const Received &r : m_lines)
        if (r.world == world && QString::fromUtf8(r.line.text).contains(text))
            return &r;
    return nullptr;
}

bool TestEngine::waitForLine(const QString &world, const QString &text, int timeoutMs)
{
    QElapsedTimer t;
    t.start();
    while (!findLine(world, text)) {
        if (t.elapsed() > timeoutMs)
            return false;
        QTest::qWait(20);
    }
    return true;
}

QByteArray TestEngine::readFromClient(QTcpSocket *client, const QByteArray &until, int timeoutMs)
{
    QByteArray got;
    QElapsedTimer t;
    t.start();
    while (!got.contains(until) && t.elapsed() < timeoutMs) {
        if (client->bytesAvailable() || client->waitForReadyRead(50))
            got += client->readAll();
        QCoreApplication::processEvents();
    }
    return got;
}

void TestEngine::session()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    const QString port = QString::number(server.serverPort());

    Engine engine;
    QSignalSpy finished(&engine, &Engine::finished);
    QList<QPair<QString, Engine::WorldEvent>> events;
    QList<Received> prompts;
    connect(&engine, &Engine::lineReceived, this,
            [this](const QString &w, const StyledLine &l) { m_lines.append({w, l}); });
    connect(&engine, &Engine::promptChanged, this,
            [&](const QString &w, const StyledLine &l) { prompts.append({w, l}); });
    connect(&engine, &Engine::worldEvent, this,
            [&](const QString &w, Engine::WorldEvent e) { events.append({w, e}); });

    // no ~/.tfrc: the test mustn't depend on (or read) the user's config
    engine.start(QStringLiteral(TF_LIB_DIR), QStringLiteral(""), false);
    QVERIFY2(waitForLine(QString(), QStringLiteral("TinyFugue version")),
             "tf's banner never reached the tf tab");
    QVERIFY(waitForLine(QString(), QStringLiteral("2026 Aaron Williams")));
    {
        int version = -1, keys = -1, williams = -1;
        for (int i = 0; i < m_lines.size(); ++i) {
            const QByteArray t = m_lines.at(i).line.text;
            if (t == "QtFugue version " QTFUGUE_VERSION ", based on TinyFugue version 5.0 beta 8")
                version = i;
            if (t.startsWith("Copyright (C) 1993") && t.contains("Ken Keys"))
                keys = i;
            if (t == "Copyright (C) 2026 Aaron Williams")
                williams = i;
        }
        QVERIFY(version >= 0 && keys == version + 1 && williams == keys + 1);
        // scripts still see tf's version, not QtFugue's
        engine.sendLine(QString(), QStringLiteral("/eval /echo ver [$(/ver)]"));
        QVERIFY(waitForLine(QString(), QStringLiteral("ver [")));
        QCOMPARE(findLine(QString(), QStringLiteral("ver ["))->line.text, QByteArray("ver [5.0 beta 8]"));
        engine.sendLine(QString(), QStringLiteral("/version"));
        QVERIFY(waitForLine(QString(), QStringLiteral("% QtFugue version " QTFUGUE_VERSION)));
        // $(...) in an expression known when a macro is compiled, traced:
        // the program must not point into the text it was compiled from
        engine.sendLine(QString(), QStringLiteral("/def traced = /test regmatch('b(.)', $$(/echo abc)) %; /echo got %{P1}"));
        engine.sendLine(QString(), QStringLiteral("/set mecho=on"));
        engine.sendLine(QString(), QStringLiteral("/traced"));
        engine.sendLine(QString(), QStringLiteral("/set mecho=off"));
        QVERIFY(waitForLine(QString(), QStringLiteral("got c")));
#ifndef Q_OS_WIN
        // output of a command, some of it late, read without waiting for it
        engine.sendLine(QString(), QStringLiteral("/quote -0 /echo -- quoted !echo one; echo two; sleep 0.3; echo three"));
        QVERIFY(waitForLine(QString(), QStringLiteral("quoted two")));
        QVERIFY(waitForLine(QString(), QStringLiteral("quoted three")));
#endif
#ifndef Q_OS_WIN
        // /sh: both output streams, in order, and the exit status
        engine.sendLine(QString(), QStringLiteral("/sh echo shell one; echo shell two >&2; printf unended; exit 3"));
        engine.sendLine(QString(), QStringLiteral("/eval /echo status %?"));
        QVERIFY(waitForLine(QString(), QStringLiteral("status 3")));
        QVERIFY(findLine(QString(), QStringLiteral("shell one")));
        QVERIFY(findLine(QString(), QStringLiteral("shell two")));
        QVERIFY(findLine(QString(), QStringLiteral("unended")));
        // it has no input to wait for, and a background command isn't waited for
        engine.sendLine(QString(), QStringLiteral("/sh cat; sleep 5 & echo after cat"));
        QVERIFY(waitForLine(QString(), QStringLiteral("after cat")));
        engine.sendLine(QString(), QStringLiteral("/echo not waiting"));
        QVERIFY(waitForLine(QString(), QStringLiteral("not waiting")));
        // output is shown while it runs; stopping ends all of it
        QSignalSpy running(&engine, &Engine::shellRunning);
        engine.sendLine(QString(), QStringLiteral("/sh echo begun; sleep 60; echo never"));
        engine.sendLine(QString(), QStringLiteral("/eval /echo stopped %?"));
        QVERIFY(waitForLine(QString(), QStringLiteral("begun")));
        QCOMPARE(running.count(), 1);
        engine.stopShell();
        QVERIFY(waitForLine(QString(), QStringLiteral("stopped -1")));
        QCOMPARE(running.count(), 2);
        QVERIFY(!findLine(QString(), QStringLiteral("never")) ||
                findLine(QString(), QStringLiteral("never"))->line.text.contains("sleep"));
#endif
        // /play: from a trigger too, but only a sound file's name
        QSignalSpy played(&engine, &Engine::playSound);
        engine.sendLine(QString(), QStringLiteral("/play -v50 my page.wav"));
        engine.sendLine(QString(), QStringLiteral("/play ../x.wav"));
        engine.sendLine(QString(), QStringLiteral("/play /etc/passwd"));
        engine.sendLine(QString(), QStringLiteral("/play http://example.org/x.mp3"));
        engine.sendLine(QString(), QStringLiteral("/echo played all"));
        QVERIFY(waitForLine(QString(), QStringLiteral("played all")));
        QCOMPARE(played.count(), 1);
        QCOMPARE(played.at(0).at(0).toString(), QStringLiteral("my page.wav"));
        QCOMPARE(played.at(0).at(1).toInt(), 50);
        // tf's help, whose index holds places in the file
        engine.sendLine(QString(), QStringLiteral("/help copyright"));
        QVERIFY(waitForLine(QString(), QStringLiteral("QtFugue is Copyright (C) 2026")));
    }

    // ---- tf's integers are long: no wrapping, no trap on LONG_MIN / -1 ----
    {
        const bool wide = sizeof(long) == 8;
        const QString min = wide ? QStringLiteral("(-9223372036854775807 - 1)")
                                 : QStringLiteral("(-2147483647 - 1)");
        engine.sendLine(QString(),
                        QStringLiteral("/eval /echo arith [$[2147483647 + 1]] [$[mod(%1, -1)]] "
                                       "[$[%1 / -1 > 0]] [$[ftime(\"%%\")]] [$[ftime(\"x%%E\")]]")
                            .arg(min));
        QVERIFY(waitForLine(QString(), QStringLiteral("arith ")));
        const QString got = QString::fromUtf8(findLine(QString(), QStringLiteral("arith "))->line.text);
        // 2147483648 is a long on 64 bits and a float where long is 32 bits;
        // either way it mustn't wrap to a negative number
        QVERIFY2(got.startsWith(QStringLiteral("arith [2147483648")), qPrintable(got));
        QVERIFY2(got.endsWith(QStringLiteral("[0] [1] [%] [x%E]")), qPrintable(got));
    }

    // ---- /export and /unset change the process's environment ----
    QVERIFY(!qEnvironmentVariableIsSet("QTFUGUE_TEST_ENV"));
    engine.sendLine(QString(), QStringLiteral("/set QTFUGUE_TEST_ENV=exported value"));
    engine.sendLine(QString(), QStringLiteral("/export QTFUGUE_TEST_ENV"));
    QTRY_COMPARE(qgetenv("QTFUGUE_TEST_ENV"), QByteArray("exported value"));
    engine.sendLine(QString(), QStringLiteral("/set QTFUGUE_TEST_ENV=changed"));
    QTRY_COMPARE(qgetenv("QTFUGUE_TEST_ENV"), QByteArray("changed"));
    engine.sendLine(QString(), QStringLiteral("/unset QTFUGUE_TEST_ENV"));
    QTRY_VERIFY(!qEnvironmentVariableIsSet("QTFUGUE_TEST_ENV"));

    // ---- define and connect ----
    engine.sendLine(QString(), QStringLiteral("/addworld testmud 127.0.0.1 ") + port);
    QTRY_VERIFY(events.contains({QStringLiteral("testmud"), Engine::Defined}));
    engine.sendLine(QString(), QStringLiteral("/connect testmud"));
    QVERIFY(server.waitForNewConnection(5000));
    QTcpSocket *client = server.nextPendingConnection();
    QVERIFY(client);
    QTRY_VERIFY(events.contains({QStringLiteral("testmud"), Engine::Connected}));
    QVERIFY(events.contains({QStringLiteral("testmud"), Engine::Connecting}));
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Connected to testmud")));

    // ---- server text, with ANSI colour, reaches the world's tab ----
    client->write("Welcome to the test MUD.\r\n\x1b[1;31mRed alert\x1b[0m plain\r\n");
    client->flush();
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Welcome to the test MUD.")));
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Red alert plain")));
    {
        const Received *r = findLine(QStringLiteral("testmud"), QStringLiteral("Red alert"));
        QVERIFY2(!r->line.attrs.isEmpty(),
                 qPrintable(QStringLiteral("text=%1 lineAttr=%2")
                                .arg(QString::fromLatin1(r->line.text.toHex(' ')))
                                .arg(r->line.lineAttr, 0, 16)));
        const quint32 a = r->line.attrAt(0);	// 'R'
        QVERIFY2((a & F_BOLD) && (a & 0xff40) == fg(1), qPrintable(QString::number(a, 16)));
        const quint32 b = r->line.attrAt(r->line.text.indexOf("plain"));
        QCOMPARE(b & 0xff44, 0u);
    }

    // ---- UTF-8 from the server arrives whole (C3 9B, "Û", is not a CSI) ----
    client->write("caf\xc3\xa9 \xc3\x9b\x1b[32mgreen\x1b[0m na\xc3\xafve\r\n");
    client->flush();
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("na\u00efve")));
    {
        const Received *r = findLine(QStringLiteral("testmud"), QStringLiteral("na\u00efve"));
        QCOMPARE(QString::fromUtf8(r->line.text), QStringLiteral("caf\u00e9 \u00dbgreen na\u00efve"));
        QCOMPARE(r->line.attrAt(int(r->line.text.indexOf("green"))) & 0xff40, fg(2));
    }

    // ---- xterm: 24-bit colour and italic, with the line's own colours ----
    client->write("\x1b[3;38;2;255;128;0mwarm\x1b[23;39m \x1b[38:2::18:52:86;9mcool\x1b[0m\r\n");
    client->flush();
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("warm cool")));
    {
        const StyledLine &l = findLine(QStringLiteral("testmud"), QStringLiteral("warm cool"))->line;
        const quint64 warm = l.attrAt(0), cool = l.attrAt(5), space = l.attrAt(4);
        QVERIFY(warm & F_ITALIC);
        QVERIFY(cool & F_STRIKE);
        QCOMPARE(space & (F_ITALIC | F_FGCOLOR), 0u);
        QCOMPARE(l.colors.size(), 2);	// numbered within the line
        QCOMPARE(attr2fgcolor(warm), 256);
        QCOMPARE(l.colors.at(0), qRgb(255, 128, 0));
        QCOMPARE(attr2fgcolor(cool), 257);
        QCOMPARE(l.colors.at(1), qRgb(18, 52, 86));
    }

    // ---- tf's attributes: #rrggbb colours, i(talic) and s(trikethrough) ----
    engine.sendLine(QString(), QStringLiteral("/echo -aC#336699,i,s hex colour"));
    QVERIFY(waitForLine(QString(), QStringLiteral("hex colour")));
    {
        const StyledLine &l = findLine(QString(), QStringLiteral("hex colour"))->line;
        const quint64 a = l.attrAt(0);
        QVERIFY((a & F_ITALIC) && (a & F_STRIKE));
        QCOMPARE(attr2fgcolor(a), 256);
        QCOMPARE(l.colors.value(0), qRgb(0x33, 0x66, 0x99));
    }
    engine.sendLine(QString(), QStringLiteral("/echo -aC#12345 bad colour"));
    QVERIFY(waitForLine(QString(), QStringLiteral("a 24-bit colour is #rrggbb")));

    // ---- a line typed in the world's tab goes to that world ----
    engine.sendLine(QStringLiteral("testmud"), QStringLiteral("say hello"));
    QVERIFY(readFromClient(client, "say hello\r\n").contains("say hello\r\n"));

    // ---- tf's own commands typed in the world's tab are run, not sent ----
    engine.sendLine(QStringLiteral("testmud"), QStringLiteral("/echo local only"));
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("local only")));

    // ---- a regexp highlight with -P, as in a .tfrc ----
    engine.sendLine(QStringLiteral("testmud"),
                    QStringLiteral("/def -p10 -F -P1Cgreen -mregexp -t'(\\S+) pages, ' hl_page"));
    client->write("Somebody pages, \"hi there\"\r\n");
    client->flush();
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Somebody pages")));
    {
        const Received *r = findLine(QStringLiteral("testmud"), QStringLiteral("Somebody pages"));
        QVERIFY(!r->line.attrs.isEmpty());
        QCOMPARE(r->line.attrAt(0) & 0xff40, fg(2));	// "Somebody": green
        QCOMPARE(r->line.attrAt(int(qstrlen("Somebody ")) + 1) & 0xff40, 0u);	// "pages"
    }

    // ---- rules from the Highlights dialog, defined in tf ----
    {
        HighlightRule every;	// every match, ignoring case
        every.pattern = QStringLiteral("dragon");
        every.caseInsensitive = true;
        every.foreground = 214;
        HighlightRule group;	// one group, bold
        group.pattern = QStringLiteral("^(\\w+) says,");
        group.part = 1;
        group.foreground = 12;
        group.bold = true;
        HighlightRule line;	// the whole line, in one world only
        line.pattern = QStringLiteral("^\\[OOC\\]");
        line.part = HighlightRule::WholeLine;
        line.background = 52;
        line.world = QStringLiteral("testmud");
        HighlightRule elsewhere = line;	// a world that isn't this one
        elsewhere.pattern = QStringLiteral("quiet");
        elsewhere.world = QStringLiteral("otherworld");
        engine.sendLine(QString(), QStringLiteral("/addworld otherworld 127.0.0.1 1"));
        elsewhere.background = 17;
        for (const QString &c : Highlights::tfCommands({every, group, line, elsewhere}))
            engine.sendLine(QString(), c);
        // tf runs typed commands between socket reads: wait for them to be
        // done before the server writes, or a line can beat a /def
        engine.sendLine(QString(), QStringLiteral("/echo rules defined"));
        QVERIFY(waitForLine(QString(), QStringLiteral("rules defined")));
        const int before = int(m_lines.size());
        client->write("A Dragon and a DRAGON fly.\r\nBob says, \"hi\"\r\n[OOC] brb\r\n"
                      "a quiet line\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("a quiet line")));
        for (int i = before; i < m_lines.size(); ++i)	// tf said nothing about them
            QVERIFY2(!m_lines.at(i).world.isEmpty(), m_lines.at(i).line.text.constData());

        const StyledLine d = findLine(QStringLiteral("testmud"), QStringLiteral("A Dragon"))->line;
        const int first = int(d.text.indexOf("Dragon")), second = int(d.text.indexOf("DRAGON"));
        QCOMPARE(d.attrAt(first) & 0xff40, fg(214));
        QCOMPARE(d.attrAt(second + 5) & 0xff40, fg(214));
        QCOMPARE(d.attrAt(0) & 0xff40, 0u);	// "A"

        const StyledLine b = findLine(QStringLiteral("testmud"), QStringLiteral("Bob says"))->line;
        QCOMPARE(b.attrAt(0) & 0xff44, fg(12) | F_BOLD);
        QCOMPARE(b.attrAt(4) & 0xff44, 0u);	// "says"

        const StyledLine o = findLine(QStringLiteral("testmud"), QStringLiteral("[OOC]"))->line;
        const quint32 bg52 = 0x80 | (52u << 16);
        QCOMPARE(o.attrAt(0) & 0xff0080, bg52);
        QCOMPARE(o.attrAt(int(o.text.size()) - 1) & 0xff0080, bg52);

        const StyledLine q = findLine(QStringLiteral("testmud"), QStringLiteral("a quiet line"))->line;
        QCOMPARE(q.attrAt(2) & 0xff0080, 0u);

        // replacing the rules removes the old ones
        for (const QString &c : Highlights::tfCommands({}))
            engine.sendLine(QString(), c);
        client->write("Another dragon.\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Another dragon.")));
        const StyledLine a = findLine(QStringLiteral("testmud"), QStringLiteral("Another dragon."))->line;
        QCOMPARE(a.attrAt(int(a.text.indexOf("dragon"))) & 0xff40, 0u);
    }

    // ---- a highlight from a .tfrc, then edited in the dialog ----
    {
        const QString cinfo = QStringLiteral("/def -p2 -F -P0Cmagenta -mregexp -t'\\<\\S+ cinfo\\'s you\\>'");
        engine.sendLine(QString(), cinfo);	// as the .tfrc does
        engine.sendLine(QString(), QStringLiteral("/echo cinfo defined"));
        QVERIFY(waitForLine(QString(), QStringLiteral("cinfo defined")));
        client->write("<Bob cinfo's you> hello\r\n<BOB CINFO'S YOU> again\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("again")));
        const StyledLine m = findLine(QStringLiteral("testmud"), QStringLiteral("<Bob cinfo"))->line;
        QCOMPARE(m.attrAt(0) & 0xff40, fg(5));	// '<', magenta
        QCOMPARE(m.attrAt(int(m.text.indexOf('>'))) & 0xff40, fg(5));
        QCOMPARE(m.attrAt(int(m.text.indexOf("hello"))) & 0xff40, 0u);
        // tf ignores case: no capital letter in the pattern
        const StyledLine up = findLine(QStringLiteral("testmud"), QStringLiteral("<BOB"))->line;
        QCOMPARE(up.attrAt(0) & 0xff40, fg(5));

        HighlightRule r;
        QVERIFY(TfDef::parseHighlight(cinfo, &r));
        r.foreground = 1;
        engine.sendLine(QString(), TfDef::purgeCommand(cinfo));
        engine.sendLine(QString(), TfDef::rewrite(cinfo, r));
        engine.sendLine(QString(), QStringLiteral("/echo cinfo rewritten"));
        QVERIFY(waitForLine(QString(), QStringLiteral("cinfo rewritten")));
        const int before = int(m_lines.size());
        client->write("<Ann cinfo's you> now red\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("now red")));
        const StyledLine n = findLine(QStringLiteral("testmud"), QStringLiteral("<Ann"))->line;
        QCOMPARE(n.attrAt(0) & 0xff40, fg(1));	// red only: the magenta trigger is gone
        for (int i = before; i < m_lines.size(); ++i)	// and tf said nothing
            QVERIFY2(!m_lines.at(i).world.isEmpty(), m_lines.at(i).line.text.constData());
    }

    // ---- watchfor.tf: names on the watchfor list are highlighted ----
    {
        engine.sendLine(QString(), QStringLiteral("/load watchfor.tf"));
        engine.sendLine(QString(), QStringLiteral("/echo watchfor loaded"));
        QVERIFY(waitForLine(QString(), QStringLiteral("watchfor loaded")));
        const int before = int(m_lines.size());
        // as "wf #list" answers: a header, wrapped over lines; not asked
        // for by the script, so shown
        client->write("Currently watching for: Aerisha B'astion Ben\r\n"
                      "Drakis-Kier Pterry iFortiTude\r\n"
                      "Pterry waves to B'astion, benny and BEN; drakis-kier nods.\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("nods.")));
        QVERIFY(findLine(QStringLiteral("testmud"), QStringLiteral("Currently watching for:")));
        QVERIFY(findLine(QStringLiteral("testmud"), QStringLiteral("Drakis-Kier Pterry")));
        const StyledLine w = findLine(QStringLiteral("testmud"), QStringLiteral("Pterry waves"))->line;
        const QByteArray t = w.text;
        const quint64 name = fg(14) | F_BOLD, mask = 0xff44;
        auto lit = [&](const char *word) {
            const int at = int(t.indexOf(word));
            return at >= 0 && (w.attrAt(at) & mask) == name
                && (w.attrAt(at + int(qstrlen(word)) - 1) & mask) == name;
        };
        QVERIFY2(lit("Pterry"), t.constData());
        QVERIFY2(lit("B'astion"), t.constData());
        QVERIFY2(lit("BEN"), t.constData());	// case ignored
        QVERIFY2(lit("drakis-kier"), t.constData());
        QVERIFY2(!lit("benny"), t.constData());	// whole words only
        QCOMPARE(w.attrAt(int(t.indexOf(" waves"))) & mask, quint64(0));
        for (int i = before; i < m_lines.size(); ++i)	// and tf said nothing
            QVERIFY2(!m_lines.at(i).world.isEmpty(), m_lines.at(i).line.text.constData());
    }

    // ---- Options > Watchfor Names: QtFugue's commands, after the .tfrc's ----
    {
        Watchfor look;
        look.foreground = 1;	// red, not bold
        look.bold = false;
        const int before = int(m_lines.size());
        for (const QString &c : look.tfCommands())	// loads it again: no effect
            engine.sendLine(QString(), c);
        engine.sendLine(QString(), QStringLiteral("/echo look set"));
        QVERIFY(waitForLine(QString(), QStringLiteral("look set")));
        client->write("Pterry again.\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Pterry again.")));
        QCOMPARE(findLine(QStringLiteral("testmud"), QStringLiteral("Pterry again."))->line.attrAt(0) & 0xff44,
                 fg(1));	// the kept list, in the new look
        look.enabled = false;
        for (const QString &c : look.tfCommands())
            engine.sendLine(QString(), c);
        engine.sendLine(QString(), QStringLiteral("/echo look off"));
        QVERIFY(waitForLine(QString(), QStringLiteral("look off")));
        client->write("Pterry once more.\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("Pterry once more.")));
        QCOMPARE(findLine(QStringLiteral("testmud"), QStringLiteral("Pterry once more."))->line.attrAt(0) & 0xff44,
                 quint64(0));
        for (int i = before; i < m_lines.size(); ++i) {	// tf said nothing but the echoes
            const Received &r = m_lines.at(i);
            QVERIFY2(!r.world.isEmpty() || r.line.text.startsWith("look "), r.line.text.constData());
        }
        for (const QString &c : Watchfor().tfCommands())	// as it was, for the login below
            engine.sendLine(QString(), c);
    }

    // ---- MCCP v2: compression that ends in the same packet as plain text ----
    engine.sendLine(QString(), QStringLiteral("/eval /echo mccp=$[features(\"MCCPv2\")]"));
    QVERIFY(waitForLine(QString(), QStringLiteral("mccp=")));
    if (findLine(QString(), QStringLiteral("mccp=1"))) {
        client->readAll();
        client->write("\xff\xfb\x56");	// IAC WILL COMPRESS2
        client->flush();
        QVERIFY(readFromClient(client, "\xff\xfd\x56").contains("\xff\xfd\x56"));	// DO
        QByteArray text;
        for (int i = 0; i < 500; ++i)
            text += "squeezed line " + QByteArray::number(i) + "\r\n";
        // qCompress() is a 4-byte length, then a whole zlib stream
        const QByteArray z = qCompress(text).mid(4);
        client->write(QByteArray("\xff\xfa\x56\xff\xf0") + z + "plain after mccp\r\n");
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("squeezed line 499")));
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("plain after mccp")));
        client->write("still answering\r\n");	// tf mustn't be stuck re-reading
        client->flush();
        QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("still answering")));
        int seen = 0;
        for (const Received &r : m_lines)
            seen += r.line.text.contains("plain after mccp");
        QCOMPARE(seen, 1);
    }

    // ---- a prompt (telnet GA) goes to the prompt, not the output ----
    client->write("Password: \xff\xf9");	// IAC GA
    client->flush();
    QTRY_VERIFY(!prompts.isEmpty() && prompts.last().line.text == "Password: ");
    QCOMPARE(prompts.last().world, QStringLiteral("testmud"));

    // ---- a typed line in tf's tab is not sent to the world ----
    client->readAll();
    engine.sendLine(QString(), QStringLiteral("not for the mud"));
    QTest::qWait(300);
    QVERIFY(!client->readAll().contains("not for the mud"));

    // ---- text is sent as Latin-1 by default, as UTF-8 when asked ----
    QVERIFY(!engine.utf8());
    engine.sendLine(QStringLiteral("testmud"),
                    QStringLiteral("caf\u00e9 \u00c0 it\u2019s \u201cq\u201d a\u2014b\u2026 \u65e5 end1"));
    {
        const QByteArray got = readFromClient(client, "end1");
        QVERIFY2(got.contains("caf\xe9 \xc0 it's \"q\" a-b... ? end1\r\n"), got.constData());
    }
    engine.setUtf8(true);
    engine.sendLine(QStringLiteral("testmud"),
                    QStringLiteral("caf\u00e9 \u00c0 \u20ac \u65e5 end2"));
    {
        // U+00C0 and the euro sign contain 0x80, which must not become NUL
        const QByteArray got = readFromClient(client, "end2");
        QVERIFY2(got.contains(QStringLiteral("caf\u00e9 \u00c0 \u20ac \u65e5 end2\r\n").toUtf8()),
                 got.toHex(' ').constData());
    }
    engine.setUtf8(false);

    // a regexp trigger written in UTF-8 (as a .tfrc saved as UTF-8 has
    // it) matches the same word sent as Latin-1
    engine.setUtf8(true);
    engine.runCommand(QStringLiteral("/def -F -mregexp -t\"^caf\u00e9 latin$\" u8re = /echo -wtestmud regexp matched latin-1"));
    engine.setUtf8(false);
    client->write("caf\xe9 latin\r\n");
    client->flush();
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("regexp matched latin-1")));

    // ---- the server closes the connection ----
    client->disconnectFromHost();
    QTRY_VERIFY(events.contains({QStringLiteral("testmud"), Engine::Disconnected}));
    QVERIFY(waitForLine(QStringLiteral("testmud"), QStringLiteral("closed by foreign host")));

    // ---- a connection that fails ----
    QTcpServer closed;
    QVERIFY(closed.listen(QHostAddress::LocalHost));
    const QString deadPort = QString::number(closed.serverPort());
    closed.close();
    engine.sendLine(QString(), QStringLiteral("/addworld deadmud 127.0.0.1 ") + deadPort);
    engine.sendLine(QString(), QStringLiteral("/connect deadmud"));
    QVERIFY(waitForLine(QStringLiteral("deadmud"), QStringLiteral("failed")) ||
            waitForLine(QString(), QStringLiteral("deadmud")));

    // ---- a login QtFugue keeps (settings or password manager) ----
    {
        QTcpServer login;
        QVERIFY(login.listen(QHostAddress::LocalHost));
        engine.setCredentials({{QStringLiteral("LoginMud"), {QStringLiteral("bob"), QStringLiteral("s3cret word")}}});
        // the world itself has none: tf takes QtFugue's when it connects
        engine.sendLine(QString(), QStringLiteral("/addworld -Ttiny loginmud 127.0.0.1 ")
                                       + QString::number(login.serverPort()));
        engine.sendLine(QString(), QStringLiteral("/connect loginmud"));
        QVERIFY(login.waitForNewConnection(5000));
        QTcpSocket *c = login.nextPendingConnection();
        const QByteArray got = readFromClient(c, "\n");
        // tf's tiny login quotes a password with a space in it
        QVERIFY2(got.contains("connect bob \"s3cret word\""), got.constData());
        // watchfor.tf (loaded above) asks for the list after logging in,
        // and hides the reply
        QByteArray more = got;
        while (!more.contains("wf #list") && c->waitForReadyRead(5000))
            more += c->readAll();
        QVERIFY2(more.contains("wf #list"), more.constData());
        c->write("Welcome back.\r\nCurrently watching for: Ann Bob\r\nCyd\r\nYou are in a room.\r\n");
        c->flush();
        QVERIFY(waitForLine(QStringLiteral("loginmud"), QStringLiteral("You are in a room.")));
        QVERIFY(findLine(QStringLiteral("loginmud"), QStringLiteral("Welcome back.")));
        QVERIFY(!findLine(QStringLiteral("loginmud"), QStringLiteral("Currently watching")));
        QVERIFY(!findLine(QStringLiteral("loginmud"), QStringLiteral("Cyd")));
        // once the list is done, the same lines show again
        c->write("Currently watching for: Ann Bob Cyd\r\nCyd waves.\r\n");
        c->flush();
        QVERIFY(waitForLine(QStringLiteral("loginmud"), QStringLiteral("Cyd waves.")));
        QVERIFY(findLine(QStringLiteral("loginmud"), QStringLiteral("Currently watching")));
        QCOMPARE(findLine(QStringLiteral("loginmud"), QStringLiteral("Cyd waves."))->line.attrAt(0) & 0xff44,
                 fg(14) | F_BOLD);
        // a world without watchfor answers "Huh?": hidden while waiting
        engine.sendLine(QString(), QStringLiteral("/set _wf_pending=loginmud"));
        engine.sendLine(QString(), QStringLiteral("/echo waiting again"));
        QVERIFY(waitForLine(QString(), QStringLiteral("waiting again")));
        c->write("Huh?  (Type \"help\" for help.)\r\nHuh? again\r\n");
        c->flush();
        QVERIFY(waitForLine(QStringLiteral("loginmud"), QStringLiteral("Huh? again")));
        QVERIFY(!findLine(QStringLiteral("loginmud"), QStringLiteral("(Type")));
        engine.sendLine(QString(), QStringLiteral("/dc loginmud"));
        QTRY_VERIFY(events.contains({QStringLiteral("loginmud"), Engine::Disconnected}));
    }

    // ---- SSL: a self-signed certificate, checked or not ----
    if (QSslSocket::supportsSsl()) {
        QSslServer tls;
        QSslConfiguration conf = QSslConfiguration::defaultConfiguration();
        conf.setLocalCertificate(QSslCertificate(QByteArray(TestCertificate)));
        conf.setPrivateKey(QSslKey(QByteArray(TestKey), QSsl::Rsa));
        tls.setSslConfiguration(conf);
        QVERIFY(tls.listen(QHostAddress::LocalHost));
        const QString tlsPort = QString::number(tls.serverPort());

        // not checked (tf's way): it connects, and says the cipher
        engine.setCertificateChecks({});
        engine.sendLine(QString(), QStringLiteral("/addworld -x tlsmud 127.0.0.1 ") + tlsPort);
        engine.sendLine(QString(), QStringLiteral("/connect tlsmud"));
        QTRY_VERIFY_WITH_TIMEOUT(events.contains({QStringLiteral("tlsmud"), Engine::Connected}), 10000);
        QVERIFY(waitForLine(QStringLiteral("tlsmud"), QStringLiteral("using cipher")));
        QTRY_VERIFY(tls.hasPendingConnections());
        QTcpSocket *s = tls.nextPendingConnection();
        s->write("Encrypted welcome\r\n");
        s->flush();
        QVERIFY(waitForLine(QStringLiteral("tlsmud"), QStringLiteral("Encrypted welcome")));
        engine.sendLine(QString(), QStringLiteral("/dc tlsmud"));

        // checked: the certificate isn't trusted, so it doesn't connect
        engine.setCertificateChecks({QStringLiteral("TlsCheck")});
        engine.sendLine(QString(), QStringLiteral("/addworld -x tlscheck 127.0.0.1 ") + tlsPort);
        engine.sendLine(QString(), QStringLiteral("/connect tlscheck"));
        QVERIFY2(waitForLine(QStringLiteral("tlscheck"), QStringLiteral("isn't trusted"), 10000)
                     || waitForLine(QString(), QStringLiteral("isn't trusted"), 100),
                 "a self-signed certificate was accepted");
        QVERIFY(!events.contains({QStringLiteral("tlscheck"), Engine::Connected}));
    } else {
        qWarning("SSL isn't available to Qt here: the SSL steps are skipped");
    }

    // ---- tf's status line reaches the GUI: the clock, a variable, the height ----
    {
        QList<QPair<int, QString>> rows;	// (rows, text of row 0)
        QObject scope;	// the connection ends with the block
        connect(&engine, &Engine::statusChanged, &scope, [&rows](int row, int n, const StyledLine &l) {
            if (row <= 0)
                rows << qMakePair(n, QString::fromUtf8(l.text));
        });
        const QString now = QTime::currentTime().toString(QStringLiteral("hh:mm"));
        const QString before = QTime::currentTime().addSecs(-60).toString(QStringLiteral("hh:mm"));
        engine.sendLine(QString(), QStringLiteral("/set qtf_status=Zebra"));
        engine.sendLine(QString(), QStringLiteral("/status_add qtf_status:6"));
        QTRY_VERIFY(!rows.isEmpty() && rows.last().second.contains(QLatin1String("Zebra")));
        QCOMPARE(rows.last().first, 1);
        QVERIFY2(rows.last().second.contains(now) || rows.last().second.contains(before),
                 qPrintable(rows.last().second));
        engine.sendLine(QString(), QStringLiteral("/set qtf_status=Yak"));
        QTRY_VERIFY(rows.last().second.contains(QLatin1String("Yak")));
        // six columns, not bytes: the accent takes one, the wide character two
        engine.sendLine(QString(), QStringLiteral("/set status_pad=_"));
        QVERIFY(!engine.utf8());	// a Latin-1 letter, then UTF-8
        engine.sendLine(QString(), QStringLiteral("/set qtf_status=Z\u00e9"));
        QTRY_VERIFY2(rows.last().second.contains(QStringLiteral("Z\u00e9____")), qPrintable(rows.last().second));
        engine.setUtf8(true);
        engine.sendLine(QString(), QStringLiteral("/set qtf_status=Z\u00e9\u65e5"));
        QTRY_VERIFY2(rows.last().second.contains(QStringLiteral("Z\u00e9\u65e5__")), qPrintable(rows.last().second));
        engine.setUtf8(false);
        engine.sendLine(QString(), QStringLiteral("/set status_height=2"));	// tf won't take 0
        QTRY_COMPARE(rows.last().first, 2);
        engine.sendLine(QString(), QStringLiteral("/set status_height=1"));
        QTRY_COMPARE(rows.last().first, 1);
    }

    // ---- no mail checking: a mailbox with mail in it goes unremarked ----
    {
        QTemporaryDir dir;
        const QString box = dir.filePath(QStringLiteral("mbox"));
        QFile f(box);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("From someone\nSubject: hi\n\nhello\n");
        f.close();
        const int before = int(m_lines.size());
        engine.sendLine(QString(), QStringLiteral("/set maildelay=1"));
        engine.sendLine(QString(), QStringLiteral("/set MAIL=") + box);
        QTest::qWait(1500);	// terminal tf would check at once, and again a second later
        engine.sendLine(QString(), QStringLiteral("/test echo(strcat(\"nmail=\", nmail()))"));
        QVERIFY(waitForLine(QString(), QStringLiteral("nmail=0")));
        for (int i = before; i < m_lines.size(); ++i)
            QVERIFY2(!m_lines.at(i).line.text.contains("have mail")
                         && !m_lines.at(i).line.text.contains("new mail"),
                     m_lines.at(i).line.text.constData());
    }

    // ---- the shown tab's world is the foreground one (the status line's @world) ----
    {
        QString status;	// row 0, as tf last formatted it
        QObject scope;	// the connection ends with the block
        connect(&engine, &Engine::statusChanged, &scope, [&status](int row, int, const StyledLine &l) {
            if (row == 0)
                status = QString::fromUtf8(l.text);
        });
        QTcpServer a, b;
        QVERIFY(a.listen(QHostAddress::LocalHost));
        QVERIFY(b.listen(QHostAddress::LocalHost));
        engine.runCommand(QStringLiteral("/addworld fga 127.0.0.1 ") + QString::number(a.serverPort()));
        engine.runCommand(QStringLiteral("/addworld fgb 127.0.0.1 ") + QString::number(b.serverPort()));
        engine.runCommand(QStringLiteral("/connect fga"));
        engine.runCommand(QStringLiteral("/connect fgb"));
        QVERIFY(a.waitForNewConnection(5000));
        QVERIFY(b.waitForNewConnection(5000));
        QTcpSocket *bs = b.nextPendingConnection();
        QTRY_VERIFY(status.contains(QLatin1String("fgb")));	// tf's /connect brings it forward

        engine.setForeground(QStringLiteral("fga"));	// its tab is shown
        QTRY_VERIFY2(status.contains(QLatin1String("fga")), qPrintable(status));
        engine.runCommand(QStringLiteral("/echo -wfgb from QtFugue"));	// leaves it be
        QVERIFY(waitForLine(QStringLiteral("fgb"), QStringLiteral("from QtFugue")));
        QVERIFY2(status.contains(QLatin1String("fga")), qPrintable(status));
        // a line for the other world (a macro there): sent to it, and back again
        engine.sendLine(QStringLiteral("fgb"), QStringLiteral("north"));
        QVERIFY(readFromClient(bs, "\n").contains("north"));
        QTest::qWait(200);
        QVERIFY2(status.contains(QLatin1String("fga")) && !status.contains(QLatin1String("fgb")),
                 qPrintable(status));
        engine.setForeground(QString());	// tf's own tab
        QTRY_VERIFY2(status.contains(QLatin1String("(no world)")), qPrintable(status));
        engine.runCommand(QStringLiteral("/dc fga"));
        engine.runCommand(QStringLiteral("/dc fgb"));
    }

    // ---- the window size reaches a world that asks for it (NAWS), and a resize too ----
    {
        QTcpServer naws;
        QVERIFY(naws.listen(QHostAddress::LocalHost));
        engine.setScreenSize(90, 30);
        // tf reports its wrap width when it wraps (wrapsize, 79): with none,
        // the window's
        engine.runCommand(QStringLiteral("/set wrapsize=0"));
        engine.runCommand(QStringLiteral("/addworld nawsmud 127.0.0.1 ") + QString::number(naws.serverPort()));
        engine.runCommand(QStringLiteral("/connect nawsmud"));
        QVERIFY(naws.waitForNewConnection(5000));
        QTcpSocket *c = naws.nextPendingConnection();
        c->write("\xff\xfd\x1f");	// IAC DO NAWS
        c->flush();
        // IAC SB NAWS <columns> <lines> IAC SE, 16 bits each
        const QByteArray first = readFromClient(c, QByteArray("\xff\xf0", 2));
        QVERIFY2(first.contains(QByteArray("\xff\xfa\x1f\x00\x5a\x00\x1e", 7)), first.toHex(' ').constData());
        engine.setScreenSize(120, 40);
        QVERIFY(readFromClient(c, QByteArray("\xff\xfa\x1f\x00\x78\x00\x28\xff\xf0", 9))
                    .contains(QByteArray("\xff\xfa\x1f\x00\x78\x00\x28", 7)));
        engine.runCommand(QStringLiteral("/dc nawsmud"));
    }

    // ---- the terminal types QtFugue reports (MTTS), repeated to end the list ----
    {
        QTcpServer tt;
        QVERIFY(tt.listen(QHostAddress::LocalHost));
        engine.runCommand(QStringLiteral("/addworld ttmud 127.0.0.1 ") + QString::number(tt.serverPort()));
        engine.runCommand(QStringLiteral("/connect ttmud"));
        QVERIFY(tt.waitForNewConnection(5000));
        QTcpSocket *c = tt.nextPendingConnection();
        c->write("\xff\xfd\x18");	// IAC DO TTYPE
        c->flush();
        QVERIFY(readFromClient(c, "\xff\xfb\x18").contains("\xff\xfb\x18"));	// IAC WILL TTYPE
        auto ask = [&] {	// IAC SB TTYPE SEND IAC SE; the answer, after IS
            c->write("\xff\xfa\x18\x01\xff\xf0");
            c->flush();
            const QByteArray got = readFromClient(c, QByteArray("\xff\xf0", 2));
            const int at = int(got.indexOf(QByteArray("\xff\xfa\x18\x00", 4)));
            return at < 0 ? got.toHex(' ') : got.mid(at + 4, got.indexOf("\xff\xf0", at) - at - 4);
        };
        QCOMPARE(ask(), QByteArray("QTFUGUE"));
        QCOMPARE(ask(), QByteArray("ANSI-256COLOR"));
        QCOMPARE(ask(), QByteArray("MTTS 2317"));
        QCOMPARE(ask(), QByteArray("MTTS 2317"));
        c->write("\xff\xfe\x18");	// IAC DONT TTYPE: start again (copyover)
        c->write("\xff\xfd\x18");
        c->flush();
        QVERIFY(readFromClient(c, "\xff\xfb\x18").contains("\xff\xfb\x18"));
        QCOMPARE(ask(), QByteArray("QTFUGUE"));
        engine.runCommand(QStringLiteral("/dc ttmud"));
    }

    // ---- tf's help: its index still finds topics, and mail's are gone ----
    engine.sendLine(QString(), QStringLiteral("/help %maildelay"));
    QVERIFY(waitForLine(QString(), QStringLiteral("Help on subject %maildelay not found")));
    engine.sendLine(QString(), QStringLiteral("/help %SHELL"));	// after the removed %MAIL
    QVERIFY(waitForLine(QString(), QStringLiteral("Shell used by /sh")));
    engine.sendLine(QString(), QStringLiteral("/help matching"));	// after the removed maildelay
    QVERIFY(waitForLine(QString(), QStringLiteral("Determines the default pattern matching")));

    // ---- quit ----
    // ---- memory errors of TinyFugue's own (the checked build sees them) ----
    {
        const QString none;
        const QStringList lines = {
            // a jump that was optimized away was written over "a"
            QStringLiteral("/def cond1 = /echo cond $[strcat(\"a\", 1 ? \"b\" : \"c\", \"d\")]"),
            QStringLiteral("/cond1"),
            // nothing left of the condition: the slot before the code was read
            QStringLiteral("/def cond2 = /if (1) /echo cond2 ok%; /endif"),
            QStringLiteral("/cond2"),
            // a constant that can't be computed left freed operands behind
            QStringLiteral("/def cond3 = /echo $[\"x\" / \"y\"]"),
            QStringLiteral("/cond3"),
            // patterns and key strings that end in a backslash
            QStringLiteral("/eval /echo glob [$[\"\" =/ \"[^a]\"]]"),
            QStringLiteral("/purge -mglob -b\\ nosuchmacro"),
            QStringLiteral("/def -b'abc\\\\' kb1 = /echo x"),
            QStringLiteral("/test status_width(\"nosuchfield\")"),
            // closing tf's own alert stream freed it while still in use
            QStringLiteral("/eval /echo closed $[tfclose(\"a\")] $[tfwrite(\"a\", \"alert works\")]"),
            // a number longer than any buffer
            QStringLiteral("/set sigfigs=700"),
            QStringLiteral("/eval /echo digits $[strlen(1e-300 / 3) > 600]"),
            QStringLiteral("/set sigfigs=15"),
            // only an attribute in the upper 32 bits differs
            QStringLiteral("/eval /echo same $[strcmpattr(decode_attr(\"a\", \"i\"), \"a\") == 0]"),
            // a server's backspace takes a whole character
            QStringLiteral("/eval /echo back [$[decode_ansi(strcat(\"caf\u00e9\", char(8), \"x\"))]]"),
            // these never finished
            QStringLiteral("/eval /echo repeated [$[strrep(\"\", 9223372036854775807)]]"),
            QStringLiteral("/eval /echo toolong [$[strrep(\"ab\", 4611686018427387904)]]"),
            // this used all memory, wrapping its own error message
            QStringLiteral("/set wrapsize=-1"),
            QStringLiteral("/test (enumcopy := warn_status)"),
            QStringLiteral("/test (bigcopy := 2147483647)"),
            QStringLiteral("/eval /echo copied %{enumcopy} %{bigcopy}"),
        };
        for (const QString &l : lines)
            engine.sendLine(none, l);
        QVERIFY(waitForLine(none, QStringLiteral("cond abd")));
        QVERIFY(waitForLine(none, QStringLiteral("cond2 ok")));
        QVERIFY(waitForLine(none, QStringLiteral("glob [0]")));
        QVERIFY(waitForLine(none, QStringLiteral("closed -1 1")));
        QVERIFY(waitForLine(none, QStringLiteral("digits 1")));
        QVERIFY(waitForLine(none, QStringLiteral("same 0")));
        QVERIFY(waitForLine(none, QStringLiteral("back [cafx]")));
        QVERIFY(waitForLine(none, QStringLiteral("repeated []")));
        QVERIFY(waitForLine(none, QStringLiteral("toolong []")));
        QVERIFY(waitForLine(none, QStringLiteral("wrapsize must be an integer")));
        QVERIFY(waitForLine(none, QStringLiteral("copied on 2147483647")));
    }

    // ---- servers that misbehave: tf must drop them, and go on ----
    {
        const QByteArray compress("\xff\xfb\x56\xff\xfa\x56\xff\xf0", 8);	// WILL, SB COMPRESS2
        const QByteArray offer("\xff\xfb\x2a", 3);	// an option tf refuses
        const QByteArray ask("\xff\xfd\x18\xff\xfa\x18\x01\xff\xf0", 9);	// DO, SB TTYPE SEND
        const QList<QPair<QString, QByteArray>> servers = {
            {QStringLiteral("badzlib"), compress + QByteArray("not compressed ").repeated(50)},
            {QStringLiteral("rudeoffers"), (offer + "some text ").repeated(400)},
            {QStringLiteral("rudeasks"), (ask + "abc").repeated(400)},
            {QStringLiteral("longline"), QByteArray(3000000, 'x') + "\r\nafter the long line\r\n"},
        };
        QTcpServer rude;
        QVERIFY(rude.listen(QHostAddress::LocalHost));
        engine.sendLine(QString(), QStringLiteral("/set mccp=1"));
        for (const auto &s : servers) {
            engine.sendLine(QString(), QStringLiteral("/addworld -Tlp %1 127.0.0.1 %2").arg(s.first).arg(rude.serverPort()));
            engine.sendLine(QString(), QStringLiteral("/connect ") + s.first);
            QVERIFY(rude.waitForNewConnection(5000));
            QTcpSocket *c = rude.nextPendingConnection();
            c->write(s.second);
            QTRY_COMPARE_WITH_TIMEOUT(c->bytesToWrite(), 0, 20000);
            if (s.first == QLatin1String("longline"))
                QVERIFY(waitForLine(s.first, QStringLiteral("after the long line"), 60000));
            c->disconnectFromHost();
            QTRY_VERIFY2_WITH_TIMEOUT(events.contains({s.first, Engine::Disconnected}), qPrintable(s.first), 20000);
            c->deleteLater();
        }
        engine.sendLine(QString(), QStringLiteral("/echo still here"));
        QVERIFY(waitForLine(QString(), QStringLiteral("still here")));
    }

    engine.quit();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
}

QTEST_MAIN(TestEngine)
#include "test_engine.moc"
