// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// End-to-end test of tf's engine through the Qt bridge, against a fake MUD
// server on 127.0.0.1.  tf's engine is a singleton, so everything runs in one
// test function, step by step.

#include "engine/engine.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

namespace {
constexpr quint32 F_BOLD = 0x0004, F_FGCOLOR = 0x0040;
constexpr int FGCOLORSHIFT = 8;
quint32 fg(int color) { return F_FGCOLOR | (quint32(color) << FGCOLORSHIFT); }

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

    // ---- quit ----
    engine.quit();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
}

QTEST_MAIN(TestEngine)
#include "test_engine.moc"
