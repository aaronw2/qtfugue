// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The window as tf starts with a .tfrc.  A program of its own: tf's engine
// runs once per process, and test_gui runs it already.

#include "engine/engine.h"
#include "ui/mainwindow.h"

#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QSettings>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QTextDocumentFragment>

class TestStartup : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void statusWorld();
};

void TestStartup::initTestCase()
{
    // settings in Qt's test folders, never the user's
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("QtFugueTest"));
    QCoreApplication::setApplicationName(QStringLiteral("QtFugueStartupTest"));
    QSettings().clear();
}

// The status line shows the world tf connects to from the .tfrc at startup,
// and then the world of whichever tab is shown.
void TestStartup::statusWorld()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QTemporaryDir dir;
    const QString config = dir.filePath(QStringLiteral("tfrc"));
    {
        QFile f(config);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("/addworld beta 127.0.0.1 %1\n").arg(server.serverPort()).toUtf8());
    }
    Engine engine;
    MainWindow window(&engine);
    window.show();
    engine.start(QStringLiteral(TF_LIB_DIR), config, true);	// tf connects to beta itself

    auto *area = window.findChild<QWidget *>(QStringLiteral("statusLine"));
    auto statusText = [area] {
        QString all;
        for (QLabel *l : area->findChildren<QLabel *>())
            all += QTextDocumentFragment::fromHtml(l->text()).toPlainText();
        return all;
    };
    QVERIFY(server.waitForNewConnection(5000));
    QTRY_VERIFY2_WITH_TIMEOUT(statusText().contains(QStringLiteral("beta")), qPrintable(statusText()), 5000);
    QTest::qWait(500);	// QtFugue's own startup commands come after: they leave it be
    QVERIFY2(statusText().contains(QStringLiteral("beta")), qPrintable(statusText()));

    auto *tabs = window.findChild<QTabWidget *>();
    tabs->setCurrentIndex(0);	// tf's tab
    QTRY_VERIFY2(statusText().contains(QStringLiteral("(no world)")), qPrintable(statusText()));
    tabs->setCurrentIndex(1);	// beta's
    QTRY_VERIFY2(statusText().contains(QStringLiteral("beta")), qPrintable(statusText()));
    engine.quit();
    QTRY_VERIFY_WITH_TIMEOUT(!engine.isRunning(), 5000);
}

QTEST_MAIN(TestStartup)
#include "test_startup.moc"
