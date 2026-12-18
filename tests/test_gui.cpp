// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The main window against two fake MUD servers: tabs per world, typing in a
// tab, highlights from a config file, the new-text marker.  Set
// QTFUGUE_SCREENSHOT=<file.png> to save a picture of the window.

#include "engine/engine.h"
#include "ui/mainwindow.h"
#include "ui/worldtab.h"

#include <QElapsedTimer>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>

class TestGui : public QObject {
    Q_OBJECT
private slots:
    void twoWorlds();
};

static QByteArray readUntil(QTcpSocket *s, const QByteArray &until, int ms = 5000)
{
    QByteArray got;
    QElapsedTimer t;
    t.start();
    while (!got.contains(until) && t.elapsed() < ms) {
        QTest::qWait(20);
        got += s->readAll();
    }
    return got;
}

static void typeLine(WorldTab *tab, const QString &text)
{
    QLineEdit *input = tab->findChild<QLineEdit *>();
    QVERIFY(input);
    input->setFocus();
    QTest::keyClicks(input, text);
    QTest::keyClick(input, Qt::Key_Return);
}

// The colour of the first character of the line containing <text>.
static QColor colorOf(WorldTab *tab, const QString &text, int offset = 0)
{
    QTextDocument *doc = tab->output()->document();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const int i = b.text().indexOf(text);
        if (i < 0)
            continue;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const int pos = f.position() - b.position();
            if (i + offset >= pos && i + offset < pos + f.length())
                return f.charFormat().foreground().color();
        }
    }
    return QColor();
}

static bool outputHas(WorldTab *tab, const QString &text)
{
    return tab && tab->output()->toPlainText().contains(text);
}

void TestGui::twoWorlds()
{
    QTcpServer serverA, serverB;
    QVERIFY(serverA.listen(QHostAddress::LocalHost));
    QVERIFY(serverB.listen(QHostAddress::LocalHost));

    QTemporaryDir dir;
    const QString config = dir.filePath(QStringLiteral("test.tfrc"));
    {
        QFile f(config);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("/addworld alpha 127.0.0.1 %1\n"
                               "/addworld beta 127.0.0.1 %2\n"
                               "/def -p1 -F -P0Cbrightblue -mregexp -t'^\\S+ pages, ' hl_pages\n"
                               "/def -p1 -F -P0Crgb530 -mregexp -t'(Alice|Bob)' hl_names\n")
                    .arg(serverA.serverPort())
                    .arg(serverB.serverPort())
                    .toUtf8());
    }

    Engine engine;
    MainWindow window(&engine);
    window.resize(900, 520);
    window.show();
    engine.start(QStringLiteral(TF_LIB_DIR), config, false);

    auto *tabs = window.findChild<QTabWidget *>();
    QVERIFY(tabs);
    auto *console = qobject_cast<WorldTab *>(tabs->widget(0));
    QVERIFY(console);
    QTRY_VERIFY_WITH_TIMEOUT(outputHas(console, QStringLiteral("TinyFugue version")), 5000);

    // connect to alpha from tf's tab
    typeLine(console, QStringLiteral("/connect alpha"));
    QTRY_VERIFY2_WITH_TIMEOUT(serverA.hasPendingConnections(),
                              qPrintable(console->output()->toPlainText().right(1500)), 5000);
    QTcpSocket *a = serverA.nextPendingConnection();
    QTRY_COMPARE(tabs->count(), 2);
    auto *alpha = qobject_cast<WorldTab *>(tabs->widget(1));
    QCOMPARE(alpha->world(), QStringLiteral("alpha"));
    QCOMPARE(tabs->currentWidget(), alpha);	// a new connection gets the focus
    QTRY_COMPARE(alpha->state(), WorldTab::Connected);

    a->write("Welcome to \x1b[1;33mAlpha\x1b[0m.\r\n"
             "Alice pages, \"meet me at the fountain\"\r\n"
             "You see Bob here.\r\n");
    a->flush();
    QTRY_VERIFY(outputHas(alpha, QStringLiteral("You see Bob here.")));
    QCOMPARE(colorOf(alpha, QStringLiteral("Alice pages")), QColor(0x5c, 0x5c, 0xff));	// brightblue
    QCOMPARE(colorOf(alpha, QStringLiteral("Bob here")), QColor(0xff, 0xaf, 0x00));	// rgb530 = xterm 214
    QCOMPARE(colorOf(alpha, QStringLiteral("Alpha.")), QColor(0xcd, 0xcd, 0x00));	// ANSI 33

    // typing in alpha's tab goes to alpha
    typeLine(alpha, QStringLiteral("say Hello, Alpha!"));
    QVERIFY(readUntil(a, "\n").contains("say Hello, Alpha!\r\n"));

    // a second world in its own tab
    typeLine(alpha, QStringLiteral("/connect beta"));
    QTRY_VERIFY_WITH_TIMEOUT(serverB.hasPendingConnections(), 5000);
    QTcpSocket *b = serverB.nextPendingConnection();
    QTRY_COMPARE(tabs->count(), 3);
    auto *beta = qobject_cast<WorldTab *>(tabs->widget(2));
    QCOMPARE(beta->world(), QStringLiteral("beta"));
    QTRY_COMPARE(beta->state(), WorldTab::Connected);
    b->write("This is Beta.\r\n");
    b->flush();
    QTRY_VERIFY(outputHas(beta, QStringLiteral("This is Beta.")));
    QVERIFY(!outputHas(alpha, QStringLiteral("This is Beta.")));

    typeLine(beta, QStringLiteral("look"));
    QVERIFY(readUntil(b, "\n").contains("look\r\n"));
    QTest::qWait(200);
    QVERIFY(!a->readAll().contains("look"));

    // text for the background tab marks it
    tabs->setCurrentWidget(beta);
    a->write("Alice arrives.\r\n");
    a->flush();
    QTRY_VERIFY(outputHas(alpha, QStringLiteral("Alice arrives.")));
    QTRY_VERIFY(tabs->tabText(1).contains(QStringLiteral("•")));
    tabs->setCurrentWidget(alpha);
    QVERIFY(!tabs->tabText(1).contains(QStringLiteral("•")));

    // beta's server goes away
    b->disconnectFromHost();
    QTRY_COMPARE(beta->state(), WorldTab::NotConnected);
    QTRY_VERIFY(tabs->tabText(2).startsWith(QLatin1Char('(')));

    tabs->setCurrentWidget(alpha);
    QTest::qWait(100);
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    if (!shot.isEmpty())
        QVERIFY(window.grab().save(shot));

    engine.quit();
    QTRY_VERIFY_WITH_TIMEOUT(!engine.isRunning(), 5000);
}

QTEST_MAIN(TestGui)
#include "test_gui.moc"
