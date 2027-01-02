// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The main window against two fake MUD servers: tabs per world, typing in a
// tab, highlights from a config file, the new-text marker.  Set
// QTFUGUE_SCREENSHOT=<file.png> to save a picture of the window.

#include "attrbits.h"

#include "core/paths.h"
#include "engine/engine.h"
#include "core/scrollback.h"
#include "core/dictionarydownload.h"
#include "core/spellchecker.h"
#include "ui/buttonsdialog.h"
#include "ui/helpwindow.h"
#include "ui/theme.h"
#include "ui/highlightdialog.h"
#include "core/tfhelp.h"
#include "core/watchfor.h"
#include "ui/watchfordialog.h"
#include "ui/tfrceditor.h"
#include "ui/colorbutton.h"
#include "ui/mainwindow.h"
#include "ui/searchbar.h"
#include "ui/tfstyle.h"
#include "ui/soundplayer.h"
#include "ui/updatedialog.h"
#include "ui/worldcombo.h"
#include "ui/worldtab.h"
#include "ui/addworlddialog.h"
#include "ui/worldsdialog.h"
#include "testcertificate.h"
#include "ui/macrosdialog.h"
#include "core/commandmacro.h"
#include "core/worlddef.h"

#include <QSignalSpy>
#include <QSslSocket>
#include <QCryptographicHash>
#include <QMessageBox>
#include <QSpinBox>
#include <QAction>
#include <QClipboard>
#include <QComboBox>
#include <QInputDialog>
#include <QSaveFile>
#include <QTcpSocket>
#include <QMenu>
#include <QTextLayout>
#include <QDir>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QToolBar>
#include <QToolTip>
#include <QHelpEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QRadioButton>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QTextBlock>
#include <QTextTable>
#include <QAbstractTextDocumentLayout>
#include <QTimer>
#include <QTextBrowser>

#include <functional>

class TestGui : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void twoWorlds();
    void restored();
    void highlightDialog();
    void highlightFromOutput();
    void tfrcHighlights();
    void links();
    void commandHistory();
    void spelling();
    void downloadDictionary();
    void typingInOutput();
    void dockMenu();
    void sendUtf8();
    void hoverText();
    void sounds();
    void worlds();
    void addAndDeleteWorld();
    void statusLine();
    void macros();
    void watchforDialog();
    void tfrcEditor();
    void helpWindow();
    void editingKeys();
    void whisperAndPage();
    void themes();
    void hotKeys();
    void worldButtons();
    void anotherCopy();
    void newRelease();
    void reportIssue();

public slots:
    void openedUrl(const QUrl &url) { m_opened << url; }

private:
    QList<QUrl> m_opened;
    bool m_tfRan = false;	// it can only once in a process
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

void TestGui::initTestCase()
{
    // settings and saved output in Qt's test folders, never the user's
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("QtFugueTest"));
    QCoreApplication::setApplicationName(QStringLiteral("QtFugueTest"));
    QDir(Scrollback::directory()).removeRecursively();
    AppSettings().clear();
}

static void typeLine(WorldTab *tab, const QString &text)
{
    InputBox *input = tab->input();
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
    m_tfRan = true;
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

    // ---- ways of sending a line ----
    const auto modeButtons = alpha->findChildren<QRadioButton *>();
    QCOMPARE(modeButtons.size(), int(InputFormats::ModeCount));
    QVERIFY(modeButtons.first()->isVisible());
    QVERIFY(modeButtons.first()->isChecked());	// Command
    alpha->setMode(InputFormats::Say);
    typeLine(alpha, QStringLiteral("Hi there"));
    QVERIFY(readUntil(a, "\n").contains("\"Hi there\r\n"));
    typeLine(alpha, QStringLiteral("/echo still a tf command"));	// not wrapped
    QTRY_VERIFY(outputHas(alpha, QStringLiteral("still a tf command")));

    alpha->setMode(InputFormats::Whisper);
    typeLine(alpha, QStringLiteral("psst"));	// nobody to whisper to: not sent
    QTest::qWait(200);
    QVERIFY(a->readAll().isEmpty());
    QCOMPARE(alpha->input()->toPlainText(), QStringLiteral("psst"));	// kept
    alpha->setTarget(QStringLiteral("Bob"));
    alpha->input()->setFocus();
    QTest::keyClick(alpha->input(), Qt::Key_Return);
    QVERIFY(readUntil(a, "\n").contains("whisper Bob=psst\r\n"));

    alpha->setMode(InputFormats::Page);
    typeLine(alpha, QStringLiteral("are you there?"));
    QVERIFY(readUntil(a, "\n").contains("page Bob=are you there?\r\n"));
    // several people, and as mail: a box only Page has, off at first
    alpha->setTarget(QStringLiteral("Bob Alice"));
    typeLine(alpha, QStringLiteral("hi both"));
    QVERIFY(readUntil(a, "\n").contains("page Bob Alice=hi both\r\n"));
    auto *mail = alpha->findChild<QCheckBox *>(QStringLiteral("pageMail"));
    QVERIFY(mail && mail->isVisible() && !mail->isChecked());
    mail->click();
    typeLine(alpha, QStringLiteral("call me"));
    QVERIFY(readUntil(a, "\n").contains("page #mail Bob Alice=call me\r\n"));
    if (qEnvironmentVariableIsSet("QTFUGUE_SCREENSHOT"))
        window.grab().save(qEnvironmentVariable("QTFUGUE_SCREENSHOT").replace(QLatin1String(".png"), QLatin1String("-mail.png")));
    alpha->setMode(InputFormats::Whisper);
    QVERIFY(!mail->isVisible());
    typeLine(alpha, QStringLiteral("psst, both"));
    QVERIFY(readUntil(a, "\n").contains("whisper Bob Alice=psst, both\r\n"));
    alpha->setMode(InputFormats::Page);
    mail->click();
    alpha->setTarget(QStringLiteral("Bob"));

    QTest::keyClick(alpha->input(), Qt::Key_5, Qt::ControlModifier);	// Ctrl+5: spoof
    QCOMPARE(alpha->mode(), InputFormats::Spoof);
    typeLine(alpha, QStringLiteral("Thunder rolls."));
    QVERIFY(readUntil(a, "\n").contains("spoof Thunder rolls.\r\n"));

    QTest::keyClick(alpha->input(), Qt::Key_6, Qt::ControlModifier);	// Ctrl+6: shout
    QCOMPARE(alpha->mode(), InputFormats::Shout);
    typeLine(alpha, QStringLiteral("Hello all"));
    QVERIFY(readUntil(a, "\n").contains("@shout Hello all\r\n"));

    QTest::keyClick(alpha->input(), Qt::Key_7, Qt::ControlModifier);	// Ctrl+7: OOC
    QCOMPARE(alpha->mode(), InputFormats::Ooc);
    typeLine(alpha, QStringLiteral("back in a minute"));
    QVERIFY(readUntil(a, "\n").contains(";back in a minute\r\n"));

    // a click picks one, and typing goes on in the input
    QTest::mouseClick(modeButtons.at(InputFormats::Say), Qt::LeftButton, {}, QPoint(8, modeButtons.at(InputFormats::Say)->height() / 2));
    QCOMPARE(alpha->mode(), InputFormats::Say);
    QVERIFY(!modeButtons.at(InputFormats::Ooc)->isChecked());
    QVERIFY(alpha->input()->hasFocus());

    // several lines at once, Shift+Enter between them
    alpha->setMode(InputFormats::Command);
    alpha->input()->setFocus();
    QTest::keyClicks(alpha->input(), QStringLiteral("north"));
    QTest::keyClick(alpha->input(), Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClicks(alpha->input(), QStringLiteral("east"));
    QCOMPARE(alpha->input()->toPlainText(), QStringLiteral("north\neast"));
    QTest::keyClick(alpha->input(), Qt::Key_Return);
    QVERIFY(readUntil(a, "east\r\n").contains("north\r\neast\r\n"));

    // the input turns red at the server's limit, counting what's sent
    const QColor normal = alpha->input()->palette().color(QPalette::Text);
    TfStyle style;
    alpha->setMode(InputFormats::Say);
    alpha->input()->setPlainText(QString(1022, QLatin1Char('x')));	// "x... = 1023 bytes
    QCOMPARE(alpha->input()->palette().color(QPalette::Text), normal);
    alpha->input()->insertPlainText(QStringLiteral("x"));	// 1024
    QCOMPARE(alpha->input()->palette().color(QPalette::Text), style.warning());
    QLabel *length = nullptr;
    for (QLabel *l : alpha->findChildren<QLabel *>())
        if (l->text().endsWith(QLatin1String("/ 1024")))
            length = l;
    QVERIFY(length);
    QCOMPARE(length->text(), QStringLiteral("1024 / 1024"));
    alpha->input()->clear();
    QCOMPARE(alpha->input()->palette().color(QPalette::Text), normal);
    alpha->setMode(InputFormats::Command);

    // ---- command buttons send to the current tab's world ----
    auto *bar = window.findChild<QToolBar *>(QStringLiteral("commandButtons"));
    QVERIFY(bar && bar->isVisible());
    QAction *wf = nullptr;
    for (QAction *act : bar->actions())
        if (act->text() == QLatin1String("wf"))
            wf = act;
    QVERIFY(wf);
    wf->trigger();
    QVERIFY(readUntil(a, "\n").contains("wf\r\n"));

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

    // ---- search the output ----
    tabs->setCurrentWidget(alpha);
    alpha->openSearch();
    SearchBar *search = alpha->searchBar();
    QVERIFY(search->isVisible());
    QTest::keyClicks(search->field(), QStringLiteral("alice"));
    QCOMPARE(search->matchCount(), 2);	// "Alice pages", "Alice arrives"
    QVERIFY(alpha->output()->textCursor().selectedText() == QLatin1String("Alice"));
    QVERIFY(search->findNext(true));
    QCOMPARE(alpha->output()->textCursor().block().text(),
             QStringLiteral("Alice pages, \"meet me at the fountain\""));
    for (QCheckBox *c : search->findChildren<QCheckBox *>())
        if (c->text().contains(QLatin1String("xpression")))
            c->setChecked(true);
    search->field()->setText(QStringLiteral("^You see (Bob|Carol)"));
    QCOMPARE(search->matchCount(), 1);
    QTest::qWait(100);
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    if (!shot.isEmpty())
        QVERIFY(window.grab().save(shot));

    search->close();
    engine.quit();
    QTRY_VERIFY_WITH_TIMEOUT(!engine.isRunning(), 5000);
}

// The next run shows the tabs and output of the last one.
void TestGui::restored()
{
    Engine engine;	// not started: only the window is tested
    MainWindow window(&engine);
    window.show();
    auto *tabs = window.findChild<QTabWidget *>();
    QCOMPARE(tabs->count(), 3);
    auto *alpha = qobject_cast<WorldTab *>(tabs->widget(1));
    auto *beta = qobject_cast<WorldTab *>(tabs->widget(2));
    QCOMPARE(alpha->world(), QStringLiteral("alpha"));
    QCOMPARE(beta->world(), QStringLiteral("beta"));
    QCOMPARE(alpha->state(), WorldTab::NotConnected);
    QVERIFY(outputHas(alpha, QStringLiteral("Alice arrives.")));
    QVERIFY(outputHas(alpha, QStringLiteral("Saved output ends")));
    QVERIFY(outputHas(beta, QStringLiteral("This is Beta.")));
    QVERIFY(!outputHas(alpha, QStringLiteral("This is Beta.")));
    // colours are kept too
    QCOMPARE(colorOf(alpha, QStringLiteral("Alice pages")), QColor(0x5c, 0x5c, 0xff));
    QCOMPARE(tabs->currentWidget(), alpha);	// the tab that was current
    // the saved output can be searched like the rest
    alpha->openSearch();
    QTest::keyClicks(alpha->searchBar()->field(), QStringLiteral("fountain"));
    QCOMPARE(alpha->searchBar()->matchCount(), 1);
}

void TestGui::highlightDialog()
{
    TfStyle style;
    HighlightDialog dlg({}, {QStringLiteral("alpha")}, &style);
    dlg.show();
    dlg.findChild<QPushButton *>(QStringLiteral("add"))->click();
    auto *pattern = dlg.findChild<QLineEdit *>(QStringLiteral("pattern"));
    auto *problem = dlg.findChild<QLabel *>(QStringLiteral("problem"));
    QTest::keyClicks(pattern, QStringLiteral("(\\w+ pages"));
    QVERIFY(problem->isVisible());	// unbalanced (
    QTest::keyClick(pattern, Qt::Key_Home);
    pattern->setText(QStringLiteral("^(\\w+) pages"));
    QVERIFY(!problem->isVisible());
    auto *part = dlg.findChild<QComboBox *>(QStringLiteral("part"));
    part->setCurrentIndex(part->findData(1));
    dlg.findChild<QPlainTextEdit *>(QStringLiteral("sample"))
        ->setPlainText(QStringLiteral("Alice pages, hi\nnothing here"));
    QCOMPARE(dlg.findChild<QLabel *>(QStringLiteral("matches"))->text(),
             QStringLiteral("Matches 1 of 2 lines."));
    const auto rules = dlg.rules();
    QCOMPARE(rules.size(), 1);
    QCOMPARE(rules.at(0).pattern, QStringLiteral("^(\\w+) pages"));
    QCOMPARE(rules.at(0).part, 1);
    QCOMPARE(rules.at(0).foreground, 11);	// a new rule starts bright yellow
    QVERIFY(rules.at(0).problem().isEmpty());
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    if (!shot.isEmpty())
        QVERIFY(dlg.grab().save(QString(shot).replace(QLatin1String(".png"),
                                                      QLatin1String("-highlights.png"))));
}

// The .tfrc's highlights show in the dialog, and an edit goes back into it.
void TestGui::highlightFromOutput()
{
    {
        AppSettings s;
        Highlights::save(s, {});
    }
    Engine engine;	// not started: the rule and the menu are tested
    MainWindow window(&engine);
    window.resize(800, 500);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *tab = qobject_cast<WorldTab *>(window.findChild<QTabWidget *>()->widget(0));
    StyledLine l;
    l.text = "Then Bob_2 waves to you.";
    tab->appendLine(l, false);
    QPlainTextEdit *out = tab->output();
    QTextCursor c(out->document()->lastBlock());
    c.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 7);	// in Bob_2
    const QPoint at = out->cursorRect(c).center();

    auto menuItem = [&]() -> QAction * {
        emit out->customContextMenuRequested(at);
        QWidget *menu = QApplication::activePopupWidget();
        return menu ? menu->findChild<QAction *>(QStringLiteral("highlightText")) : nullptr;
    };
    QVERIFY(!menuItem());	// nothing selected
    QVERIFY(QApplication::activePopupWidget());
    QApplication::activePopupWidget()->close();

    QTest::mouseDClick(out->viewport(), Qt::LeftButton, {}, at);
    QCOMPARE(out->textCursor().selectedText(), QStringLiteral("Bob_2"));
    QTest::mouseClick(out->viewport(), Qt::RightButton, {}, at);	// keeps the selection
    QCOMPARE(out->textCursor().selectedText(), QStringLiteral("Bob_2"));
    for (int i = 0; i < 2; ++i) {	// the second time adds no second rule
        QAction *hl = menuItem();
        QVERIFY(hl);
        QCOMPARE(hl->text(), QStringLiteral("&Highlight \"Bob_2\""));
        hl->trigger();
        QApplication::activePopupWidget()->close();
        AppSettings s;
        const auto rules = Highlights::load(s);
        QCOMPARE(rules.size(), 1);
        QCOMPARE(rules.at(0).pattern, QStringLiteral("\\bBob_2\\b"));
        QVERIFY(rules.at(0).caseInsensitive && rules.at(0).enabled);
        QCOMPARE(rules.at(0).foreground, 11);
    }
    QVERIFY(out->toPlainText().contains(QStringLiteral("New lines will show \"Bob_2\" highlighted")));
    AppSettings s;
    Highlights::save(s, {});
}

void TestGui::tfrcHighlights()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral(".tfrc"));
    const QByteArray line = "/def -p2 -F -P0Cmagenta -mregexp -t'\\<\\S+ cinfo\\'s you\\>'";
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("/addworld taps example.org 2069\n" + line + "\n/load stdlib.tf\n");
    }
    Engine engine;	// not started: the file is what's tested
    MainWindow window(&engine);
    window.setTfrcPath(path);
    window.show();

    QString listed;
    bool ticked = false;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<HighlightDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        auto *list = dlg->findChild<QListWidget *>();
        QCOMPARE(list->count(), 1);
        listed = list->item(0)->text();
        list->setCurrentRow(0);
        ticked = dlg->findChild<QCheckBox *>(QStringLiteral("inTfrc"))->isChecked();
        dlg->findChild<QCheckBox *>(QStringLiteral("bold"))->setChecked(true);
        dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    });
    window.editHighlights();
    QCOMPARE(listed, QStringLiteral("\\<\\S+ cinfo's you\\>   (.tfrc)"));
    QVERIFY(ticked);

    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), QByteArray("/addworld taps example.org 2069\n"
                                     "/def -p2 -F -P0BCmagenta -mregexp -t'\\<\\S+ cinfo\\'s you\\>'\n"
                                     "/load stdlib.tf\n"));
    QVERIFY(QFile::exists(path + QStringLiteral(".qtfugue-backup")));
    // and QtFugue's own settings didn't get a copy
    AppSettings s;
    QCOMPARE(Highlights::load(s).size(), 0);
}

// Web links in the output are marked, and a click opens them.
void TestGui::links()
{
    // a stand-in for the browser
    QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "openedUrl");
    QDesktopServices::setUrlHandler(QStringLiteral("http"), this, "openedUrl");
    TfStyle style;
    InputFormats formats;
    WorldTab tab(QStringLiteral("linktest"), &style, &formats);
    tab.resize(700, 400);
    tab.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tab));
    StyledLine l;
    l.text = "    (crappy ai pic: https://drgndreams.blob.core.windows.net/shean/q/shean%20q%20security.jpg )";
    tab.appendLine(l, false);
    l.text = "no link here, and then www.example.com.";
    tab.appendLine(l, false);

    QTextDocument *doc = tab.output()->document();
    auto pointAt = [&](int pos) {	// the middle of the character at pos
        QTextCursor a(doc), b(doc);
        a.setPosition(pos);
        b.setPosition(pos + 1);
        const QRect ra = tab.output()->cursorRect(a), rb = tab.output()->cursorRect(b);
        return QPoint((ra.left() + rb.left()) / 2, ra.center().y());
    };
    const QString first = doc->firstBlock().text();
    const int h = int(first.indexOf(QLatin1String("https")));
    const int dot = int(first.indexOf(QLatin1String(".jpg")));
    const QUrl a(QStringLiteral("https://drgndreams.blob.core.windows.net/shean/q/shean%20q%20security.jpg"));
    QCOMPARE(tab.linkAt(pointAt(h)), a);
    QCOMPARE(tab.linkAt(pointAt(dot + 3)), a);	// the "g"
    QVERIFY(tab.linkAt(pointAt(h - 2)).isEmpty());	// the ":" before it
    QVERIFY(tab.linkAt(pointAt(dot + 5)).isEmpty());	// the " )" after it
    // looks like a link
    QTextCursor c(doc);
    c.setPosition(h + 1);
    QVERIFY(c.charFormat().fontUnderline());
    QCOMPARE(c.charFormat().foreground().color(), style.link());

    QWidget *view = tab.output()->viewport();
    QTest::mouseClick(view, Qt::LeftButton, {}, pointAt(h + 10));
    QCOMPARE(m_opened, QList<QUrl>{a});
    // dragging across it selects text and opens nothing
    QTest::mousePress(view, Qt::LeftButton, {}, pointAt(h + 2));
    QTest::mouseMove(view, pointAt(h + 30));
    QTest::mouseRelease(view, Qt::LeftButton, {}, pointAt(h + 30));
    QCOMPARE(m_opened.size(), 1);
    QVERIFY(!tab.output()->textCursor().selectedText().isEmpty());

    const QString second = doc->lastBlock().text();
    const int w = doc->lastBlock().position() + int(second.indexOf(QLatin1String("www")));
    QTest::mouseClick(view, Qt::LeftButton, {}, pointAt(w + 4));
    QCOMPARE(m_opened.last(), QUrl(QStringLiteral("http://www.example.com")));
    QTest::mouseClick(view, Qt::LeftButton, {}, pointAt(doc->lastBlock().position() + 2));	// "no"
    QCOMPARE(m_opened.size(), 2);
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    if (!shot.isEmpty()) {
        tab.output()->moveCursor(QTextCursor::End);	// no selection in the picture
        QVERIFY(tab.grab().save(QString(shot).replace(QLatin1String(".png"), QLatin1String("-links.png"))));
    }
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
    QDesktopServices::unsetUrlHandler(QStringLiteral("http"));
}

// tf's ways through the lines sent, in a tab's input box.
void TestGui::commandHistory()
{
#ifdef Q_OS_MACOS
    const auto control = Qt::MetaModifier;	// the Control key
    const auto searchSent = Qt::MetaModifier | Qt::AltModifier;
#else
    const auto control = Qt::ControlModifier;
    const auto searchSent = Qt::AltModifier;
#endif
    TfStyle style;
    InputFormats formats;
    QStringList sent;
    {
        WorldTab tab(QStringLiteral("historytest"), &style, &formats);
        tab.resize(700, 400);
        tab.show();
        connect(&tab, &WorldTab::lineEntered, this,
                [&](const QString &, const QString &line) { sent << line; });
        for (const char *l : {"look", "page Bob=hi", "north", "page Ann=yo"})
            typeLine(&tab, QString::fromLatin1(l));
        QCOMPARE(sent.size(), 4);
        InputBox *in = tab.input();

        QTest::keyClicks(in, QStringLiteral("draft"));
        QTest::keyClick(in, Qt::Key_Up);
        QCOMPARE(in->toPlainText(), QStringLiteral("page Ann=yo"));
        QTest::keyClick(in, Qt::Key_Up);
        QCOMPARE(in->toPlainText(), QStringLiteral("north"));
        QTest::keyClick(in, Qt::Key_P, control);	// tf's ^P
        QCOMPARE(in->toPlainText(), QStringLiteral("page Bob=hi"));
        QTest::keyClick(in, Qt::Key_N, control);	// ^N
        QTest::keyClick(in, Qt::Key_Down);
        QTest::keyClick(in, Qt::Key_Down);
        QCOMPARE(in->toPlainText(), QStringLiteral("draft"));	// what was being typed

        // Enter sends a recalled line again
        QTest::keyClick(in, Qt::Key_Up);
        QTest::keyClick(in, Qt::Key_Up);
        QTest::keyClick(in, Qt::Key_Return);
        QCOMPARE(sent.last(), QStringLiteral("north"));
        QVERIFY(in->toPlainText().isEmpty());

        // Alt+P: earlier lines starting with what's typed (tf's Esc-p)
        QTest::keyClicks(in, QStringLiteral("pa"));
        QTest::keyClick(in, Qt::Key_P, searchSent);
        QCOMPARE(in->toPlainText(), QStringLiteral("page Ann=yo"));
        QTest::keyClick(in, Qt::Key_P, searchSent);
        QCOMPARE(in->toPlainText(), QStringLiteral("page Bob=hi"));
        QTest::keyClick(in, Qt::Key_N, searchSent);
        QCOMPARE(in->toPlainText(), QStringLiteral("page Ann=yo"));
        in->clear();

        // in a box of several lines, the arrows move between them first
        QTest::keyClicks(in, QStringLiteral("one"));
        QTest::keyClick(in, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(in, QStringLiteral("two"));
        QTest::keyClick(in, Qt::Key_Up);
        QCOMPARE(in->toPlainText(), QStringLiteral("one\ntwo"));	// moved up, no recall
        QCOMPARE(in->textCursor().blockNumber(), 0);
        QTest::keyClick(in, Qt::Key_Up);
        QCOMPARE(in->toPlainText(), QStringLiteral("north"));	// now it recalls
        in->clear();
    }
    // the next run has them
    WorldTab again(QStringLiteral("historytest"), &style, &formats);
    again.show();
    QTest::keyClick(again.input(), Qt::Key_Up);
    QCOMPARE(again.input()->toPlainText(), QStringLiteral("north"));
    // each world has its own
    WorldTab other(QStringLiteral("someotherworld"), &style, &formats);
    other.show();
    QTest::keyClick(other.input(), Qt::Key_Up);
    QVERIFY(other.input()->toPlainText().isEmpty());
}

// The ranges of the input box's first line marked as misspelled.
static QList<QPair<int, int>> marked(WorldTab *tab)
{
    QList<QPair<int, int>> out;
    const auto formats = tab->input()->document()->firstBlock().layout()->formats();
    for (const auto &f : formats)
        if (f.format.underlineStyle() == QTextCharFormat::SpellCheckUnderline)
            out << qMakePair(f.start, f.length);
    return out;
}

void TestGui::spelling()
{
    if (!SpellChecker::builtIn())
        QSKIP("built without Hunspell");
    // two small dictionaries, the second knowing "helo"
    QTemporaryDir dir;
    for (const auto &[lang, words] : {qMakePair(QStringLiteral("tt_TT"), QByteArray("2\nhello\nworld\n")),
                                      qMakePair(QStringLiteral("uu_UU"), QByteArray("2\nhelo\nworld\n"))}) {
        QFile aff(dir.path() + QLatin1Char('/') + lang + QStringLiteral(".aff"));
        QVERIFY(aff.open(QIODevice::WriteOnly));
        aff.write("SET UTF-8\n");
        QFile dic(dir.path() + QLatin1Char('/') + lang + QStringLiteral(".dic"));
        QVERIFY(dic.open(QIODevice::WriteOnly));
        dic.write(words);
    }
    qputenv("DICPATH", QFile::encodeName(dir.path()));
    AppSettings().setValue(QStringLiteral("spelling/language"), QStringLiteral("tt_TT"));
    AppSettings().remove(QStringLiteral("spelling/asYouType"));

    Engine engine;	// not started: only the window is tested
    MainWindow window(&engine);
    window.show();
    auto *tabs = window.findChild<QTabWidget *>();
    tabs->setCurrentIndex(0);
    auto *tab = qobject_cast<WorldTab *>(tabs->widget(0));
    auto *asYouType = window.findChild<QAction *>(QStringLiteral("spellAsYouType"));
    QVERIFY(asYouType);
    QVERIFY(asYouType->isChecked());	// on unless turned off
    QVERIFY(window.findChild<QAction *>(QStringLiteral("checkSpelling")));

    // the dictionaries found, the loaded one ticked
    auto *dicts = window.findChild<QMenu *>(QStringLiteral("dictionaryMenu"));
    QVERIFY(dicts);
    QStringList langs;
    QString ticked;
    for (QAction *a : dicts->actions()) {
        if (a->data().isValid())
            langs << a->data().toString();
        if (a->isChecked())
            ticked = a->data().toString();
    }
    QVERIFY(langs.contains(QStringLiteral("tt_TT")) && langs.contains(QStringLiteral("uu_UU")));
    QCOMPARE(ticked, QStringLiteral("tt_TT"));

    // misspelled words are marked as they are typed; tf commands aren't
    QTest::keyClicks(tab->input(), QStringLiteral("helo world"));
    QCOMPARE(marked(tab), (QList<QPair<int, int>>{{0, 4}}));
    tab->input()->setPlainText(QStringLiteral("/helo"));
    QVERIFY(marked(tab).isEmpty());
    tab->input()->setPlainText(QStringLiteral("helo world"));

    // turned off: nothing marked, in every tab, and remembered
    asYouType->setChecked(false);
    QVERIFY(marked(tab).isEmpty());
    QVERIFY(!tab->spellCheckAsYouType());
    QCOMPARE(AppSettings().value(QStringLiteral("spelling/asYouType")).toBool(), false);
    asYouType->setChecked(true);
    QCOMPARE(marked(tab).size(), 1);

    // another dictionary: the box is checked again, and the choice kept
    for (QAction *a : dicts->actions())
        if (a->data().toString() == QStringLiteral("uu_UU"))
            a->trigger();
    QVERIFY(marked(tab).isEmpty());
    QCOMPARE(AppSettings().value(QStringLiteral("spelling/language")).toString(), QStringLiteral("uu_UU"));
    qunsetenv("DICPATH");
}

// A Mac's Options › Dock Icon When Text Arrives: a badge unless another is
// chosen, which is kept.  Other systems don't have it.
void TestGui::dockMenu()
{
    const QString setting = QStringLiteral("window/dockNotice");
    AppSettings().remove(setting);
    Engine engine;	// not started: only the window is tested
    auto ticked = [](const MainWindow &w) {
        QStringList out;
        const auto actions = w.findChild<QMenu *>(QStringLiteral("dockMenu"))->actions();
        for (const QAction *a : actions)
            if (a->isChecked())
                out << a->data().toString();
        return out;
    };
    {
        MainWindow window(&engine);
        auto *menu = window.findChild<QMenu *>(QStringLiteral("dockMenu"));
#ifndef Q_OS_MACOS
        QVERIFY(!menu);
        return;
#endif
        QVERIFY(menu);
        QCOMPARE(ticked(window), QStringList{QStringLiteral("badge")});
        for (QAction *a : menu->actions())
            if (a->data().toString() == QLatin1String("bounce"))
                a->trigger();
        QCOMPARE(ticked(window), QStringList{QStringLiteral("bounce")});
    }
    QCOMPARE(AppSettings().value(setting).toString(), QStringLiteral("bounce"));
    MainWindow again(&engine);
    QCOMPARE(ticked(again), QStringList{QStringLiteral("bounce")});
    AppSettings().remove(setting);
}

// Typing after a click in the output goes to the input box, the first letter
// too; copying and moving through the output don't.
void TestGui::typingInOutput()
{
    TfStyle style;
    InputFormats formats;
    WorldTab tab(QStringLiteral("typingtest"), &style, &formats);
    QSignalSpy sent(&tab, &WorldTab::lineEntered);
    tab.show();
    tab.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&tab));
    QPlainTextEdit *out = tab.output();
    InputBox *in = tab.input();
    out->setPlainText(QStringLiteral("hello world"));
    auto click = [&] {
        QTest::mouseClick(out->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        return out->hasFocus();
    };

    QVERIFY(click());
    QTest::keyClick(out, 'H', Qt::ShiftModifier);
    QVERIFY(in->hasFocus());
    QCOMPARE(in->toPlainText(), QStringLiteral("H"));
    QVERIFY(click());
    QTest::keyClick(out, Qt::Key_Space);
    QCOMPARE(in->toPlainText(), QStringLiteral("H "));
    QVERIFY(click());
    QTest::keyClick(out, Qt::Key_Backspace);
    QVERIFY(in->hasFocus());
    QCOMPARE(in->toPlainText(), QStringLiteral("H"));

    // copied there, then pasted into the box
    QVERIFY(click());
    QTest::keySequence(out, QKeySequence::SelectAll);
    QTest::keySequence(out, QKeySequence::Copy);
    QVERIFY(out->hasFocus());
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("hello world"));
    QTest::keySequence(out, QKeySequence::Paste);
    QVERIFY(in->hasFocus());
    QCOMPARE(in->toPlainText(), QStringLiteral("Hhello world"));
    QCOMPARE(out->textCursor().selectedText(), QStringLiteral("hello world"));	// still selected

    // these stay in the output
    QVERIFY(click());
    for (int key : {Qt::Key_Left, Qt::Key_Down, Qt::Key_PageUp, Qt::Key_Home, Qt::Key_End, Qt::Key_Shift, Qt::Key_Escape}) {
        QTest::keyClick(out, Qt::Key(key));
        QVERIFY(out->hasFocus());
    }

    // Enter goes back to the box, and sends only from there
    QTest::keyClick(out, Qt::Key_Return);
    QVERIFY(in->hasFocus());
    QCOMPARE(sent.size(), 0);
    QTest::keyClick(in, Qt::Key_Return);
    QCOMPARE(sent.size(), 1);
    QCOMPARE(out->toPlainText(), QStringLiteral("hello world"));
}

// Options › Dictionary › Download Dictionary, from a web server of ours: one
// that has the files, then one that doesn't.
void TestGui::downloadDictionary()
{
    if (!SpellChecker::builtIn())
        QSKIP("built without Hunspell");
    QDir(DictionaryDownload::directory()).removeRecursively();
    QVERIFY(DictionaryDownload::languages().contains(QStringLiteral("en_US")));
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    bool missing = false;
    QStringList asked;
    connect(&server, &QTcpServer::newConnection, &server, [&] {
        QTcpSocket *s = server.nextPendingConnection();
        connect(s, &QTcpSocket::readyRead, s, [&, s] {
            const QByteArray path = s->readAll().split(' ').value(1);
            asked << QString::fromLatin1(path);
            const QByteArray body = path.endsWith(".aff") ? "SET UTF-8\n" : "1\nzyzzyva\n";
            s->write((missing ? "HTTP/1.1 404 Not Found" : "HTTP/1.1 200 OK")
                     + QByteArray("\r\nConnection: close\r\nContent-Length: ") + QByteArray::number(body.size())
                     + "\r\n\r\n" + body);
            s->disconnectFromHost();
        });
    });
    DictionaryDownload::setSource(QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort())));

    Engine engine;	// not started: only the window is tested
    MainWindow window(&engine);
    window.show();
    auto download = [&](const QString &code) {
        QTimer::singleShot(0, &window, [&window, code] {
            auto *dlg = window.findChild<QInputDialog *>();
            QVERIFY(dlg);
            const QStringList names = dlg->comboBoxItems().filter(QStringLiteral(" - ") + code);
            QCOMPARE(names.size(), 1);
            dlg->setTextValue(names.first());
            dlg->accept();
        });
        auto *action = window.findChild<QAction *>(QStringLiteral("downloadDictionary"));
        QVERIFY(action);
        action->trigger();
    };

    // downloaded, in use and remembered
    download(QStringLiteral("de_DE"));
    QCOMPARE(asked, (QStringList{QStringLiteral("/de/de_DE_frami.aff"), QStringLiteral("/de/de_DE_frami.dic")}));
    QVERIFY(QFile::exists(DictionaryDownload::directory() + QStringLiteral("/de_DE.dic")));
    QCOMPARE(AppSettings().value(QStringLiteral("spelling/language")).toString(), QStringLiteral("de_DE"));
    SpellChecker spell;
    QVERIFY(spell.load(QStringLiteral("de_DE")));
    QVERIFY(spell.check(QStringLiteral("zyzzyva")));
    QVERIFY(!spell.check(QStringLiteral("zyzyva")));

    // not there: it says so, and leaves things as they were
    missing = true;
    bool warned = false;
    QTimer closer;
    connect(&closer, &QTimer::timeout, &window, [&] {
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            warned = true;
            box->accept();
        }
    });
    closer.start(20);
    download(QStringLiteral("it_IT"));
    QVERIFY(warned);
    QVERIFY(!QFile::exists(DictionaryDownload::directory() + QStringLiteral("/it_IT.aff")));
    QCOMPARE(AppSettings().value(QStringLiteral("spelling/language")).toString(), QStringLiteral("de_DE"));

    DictionaryDownload::setSource(QUrl());
    QDir(DictionaryDownload::directory()).removeRecursively();
    AppSettings().remove(QStringLiteral("spelling/language"));
}

// Options › Worlds: the .tfrc's worlds edited in place, a new one kept in
// QtFugue's settings, SSL and certificate checking.
void TestGui::sendUtf8()
{
    AppSettings().remove(QStringLiteral("text/utf8"));
    {
        Engine engine;	// not started: only the window is tested
        MainWindow window(&engine);
        auto *utf8 = window.findChild<QAction *>(QStringLiteral("sendUtf8"));
        QVERIFY(utf8);
        QVERIFY(utf8->isCheckable());
        QVERIFY(!utf8->isChecked());	// off unless turned on: Fuzzball MUCK
        QVERIFY(!engine.utf8());
        utf8->setChecked(true);
        QVERIFY(engine.utf8());
        QCOMPARE(AppSettings().value(QStringLiteral("text/utf8")).toBool(), true);
    }
    {
        Engine engine;	// the next run starts with it on
        MainWindow window(&engine);
        QVERIFY(window.findChild<QAction *>(QStringLiteral("sendUtf8"))->isChecked());
        QVERIFY(engine.utf8());
    }
    AppSettings().remove(QStringLiteral("text/utf8"));
}

void TestGui::hoverText()
{
    AppSettings().remove(QStringLiteral("window/hoverText"));
    // does hovering over the first way of sending show its tip?
    auto tipShown = [](MainWindow &window) {
        QToolTip::hideText();
        if (!QTest::qWaitFor([] { return !QToolTip::isVisible(); }))
            qWarning("the last tip is still up");
        auto *w = window.findChild<QRadioButton *>();
        QHelpEvent e(QEvent::ToolTip, QPoint(5, 5), w->mapToGlobal(QPoint(5, 5)));
        QApplication::sendEvent(w, &e);
        return QToolTip::isVisible();
    };
    {
        Engine engine;	// not started: only the window is tested
        MainWindow window(&engine);
        window.show();
        auto *hover = window.findChild<QAction *>(QStringLiteral("showHoverText"));
        QVERIFY(hover && hover->isChecked());	// on unless turned off
        QVERIFY(tipShown(window));
        hover->setChecked(false);
        QVERIFY(!tipShown(window));
        QCOMPARE(AppSettings().value(QStringLiteral("window/hoverText")).toBool(), false);
    }
    {
        Engine engine;	// the next run starts with it off
        MainWindow window(&engine);
        window.show();
        auto *hover = window.findChild<QAction *>(QStringLiteral("showHoverText"));
        QVERIFY(!hover->isChecked());
        QVERIFY(!tipShown(window));
        hover->setChecked(true);
        QVERIFY(tipShown(window));
    }
    QToolTip::hideText();
    AppSettings().remove(QStringLiteral("window/hoverText"));
}

// /play, a highlight's sound, and the limits.  The files are silent.
void TestGui::sounds()
{
    QTemporaryDir dir;
    auto wav = [&](const QString &name) {
        const int n = 800;	// 0.1 s of silence
        QByteArray b("RIFF");
        auto num = [&](quint32 v, int bytes) {
            for (int i = 0; i < bytes; ++i)
                b += char(v >> (8 * i));
        };
        num(36 + n * 2, 4);
        b += "WAVEfmt ";
        num(16, 4);
        num(1, 2);
        num(1, 2);
        num(8000, 4);
        num(16000, 4);
        num(2, 2);
        num(16, 2);
        b += "data";
        num(n * 2, 4);
        b += QByteArray(n * 2, '\0');
        QFile f(dir.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write(b) == b.size();
    };
    QVERIFY(wav(QStringLiteral("page.wav")) && wav(QStringLiteral("b.wav")) && wav(QStringLiteral("bad%name.wav")));
    AppSettings().setValue(QStringLiteral("sound/folder"), dir.path());
    {
        Engine engine;
        MainWindow window(&engine);
        window.show();
        auto *player = window.findChild<SoundPlayer *>();
        QVERIFY(player);
        QCOMPARE(player->sounds(), QStringList({QStringLiteral("b.wav"), QStringLiteral("page.wav"),
                                               QStringLiteral("paper.ogg"), QStringLiteral("psst.ogg"),
                                               QStringLiteral("sniffs.ogg")}));
        for (const QString &own : {QStringLiteral("paper.ogg"), QStringLiteral("psst.ogg"),
                                   QStringLiteral("sniffs.ogg")}) {
            QVERIFY(QFile::exists(QStringLiteral(":/sounds/") + own));
            QVERIFY(player->preview(own).isEmpty());
#if QTFUGUE_SOUND
            auto *media = player->findChildren<QObject *>(Qt::FindDirectChildrenOnly).last();
            QTRY_VERIFY(media->property("duration").toLongLong() > 300);	// it could be read
#endif
        }
        player->stop();
        QSignalSpy started(player, &SoundPlayer::started);
        emit engine.playSound(QStringLiteral("page.wav"), 100);
        QCOMPARE(started.count(), 1);
        emit engine.playSound(QStringLiteral("page.wav"), 100);	// at once again: left out
        QCOMPARE(started.count(), 1);
        // a missing file is told once
        auto *tab = qobject_cast<WorldTab *>(window.findChild<QTabWidget *>()->widget(0));
        emit engine.playSound(QStringLiteral("none.wav"), 100);
        emit engine.playSound(QStringLiteral("none.wav"), 100);
        QTRY_VERIFY(tab->output()->toPlainText().contains(QStringLiteral("There is no sound none.wav")));
        QCOMPARE(tab->output()->toPlainText().count(QStringLiteral("none.wav")), 1);
        QVERIFY(!player->play(QStringLiteral("../page.wav")).isEmpty());
        // no flood
        for (int i = 0; i < 3 * SoundPlayer::MaxStarts; ++i) {
            const QString name = QStringLiteral("f%1.wav").arg(i);
            QVERIFY(wav(name));
            QVERIFY(player->play(name).isEmpty());
        }
        QCOMPARE(started.count(), int(SoundPlayer::MaxStarts));
        QTest::qWait(500);	// they end, or have no device to play on
    }
    {
        Engine engine;
        MainWindow window(&engine);
        auto *player = window.findChild<SoundPlayer *>();
        QSignalSpy started(player, &SoundPlayer::started);
        auto *mute = window.findChild<QAction *>(QStringLiteral("muteSounds"));
        QCOMPARE(mute != nullptr, SoundPlayer::builtIn());
        player->setMuted(true);
        QVERIFY(player->play(QStringLiteral("page.wav")).isEmpty());
        QCOMPARE(started.count(), 0);
        player->setMuted(false);
        QVERIFY(player->play(QStringLiteral("page.wav")).isEmpty());
        QCOMPARE(started.count(), 1);
    }
    {
        TfStyle style;
        HighlightRule r;
        r.pattern = QStringLiteral("Bob");
        r.sound = QStringLiteral("gone.wav");
        HighlightDialog dlg({r}, {}, &style);
        QString heard;
        dlg.setSounds({QStringLiteral("page.wav")}, QString(), [&](const QString &s, int volume) { heard = s + QString::number(volume); });
        auto *sound = dlg.findChild<QComboBox *>(QStringLiteral("sound"));
        QCOMPARE(sound->currentText(), QStringLiteral("gone.wav"));	// kept, though it's missing
        QCOMPARE(dlg.rules().at(0).sound, QStringLiteral("gone.wav"));
        sound->setCurrentIndex(sound->findData(QStringLiteral("page.wav")));
        dlg.findChild<QSpinBox *>(QStringLiteral("soundVolume"))->setValue(30);
        dlg.findChild<QPushButton *>(QStringLiteral("playSound"))->click();
        QCOMPARE(heard, QStringLiteral("page.wav30"));
        QCOMPARE(dlg.rules().at(0).soundVolume, 30);
        QCOMPARE(dlg.rules().at(0).sound, QStringLiteral("page.wav"));
        QVERIFY(dlg.rules().at(0).problem().isEmpty());	// a sound is enough
    }
    AppSettings().remove(QStringLiteral("sound"));
}

void TestGui::worlds()
{
    AppSettings().remove(QStringLiteral("worlds"));
    AppSettings().remove(QStringLiteral("worldOptions"));
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral(".tfrc"));
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("/addworld taps example.org 2069\n");
    }
    Engine engine;	// not started: the files and settings are what's tested
    MainWindow window(&engine);
    window.setTfrcPath(path);
    window.show();

    QString listed, problem;
    bool verifyUsableWithoutSsl = true, verifyUsableWithSsl = false, newVerify = false, newInTfrc = false;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<WorldsDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        auto *list = dlg->findChild<QListWidget *>();
        QCOMPARE(list->count(), 1);
        listed = list->item(0)->text();
        list->setCurrentRow(0);
        auto *ssl = dlg->findChild<QCheckBox *>(QStringLiteral("ssl"));
        auto *verify = dlg->findChild<QCheckBox *>(QStringLiteral("verify"));
        verifyUsableWithoutSsl = verify->isEnabled();
        ssl->setChecked(true);
        verifyUsableWithSsl = verify->isEnabled();
        verify->setChecked(true);

        // a new world
        dlg->findChild<QPushButton *>(QStringLiteral("add"))->click();
        newVerify = verify->isChecked();	// checked once it is secure
        newInTfrc = dlg->findChild<QCheckBox *>(QStringLiteral("inTfrc"))->isChecked();
        dlg->findChild<QCheckBox *>(QStringLiteral("inTfrc"))->setChecked(false);
        dlg->findChild<QCheckBox *>(QStringLiteral("passwordManager"))->setChecked(false);
        dlg->findChild<QLineEdit *>(QStringLiteral("name"))->setText(QStringLiteral("TAPS"));
        problem = dlg->findChild<QLabel *>(QStringLiteral("problem"))->text();
        dlg->findChild<QLineEdit *>(QStringLiteral("name"))->setText(QStringLiteral("newmud"));
        dlg->findChild<QLineEdit *>(QStringLiteral("host"))->setText(QStringLiteral("new.example.org"));
        dlg->findChild<QLineEdit *>(QStringLiteral("port"))->setText(QStringLiteral("4242"));
        dlg->findChild<QLineEdit *>(QStringLiteral("character"))->setText(QStringLiteral("bob"));
        dlg->findChild<QLineEdit *>(QStringLiteral("password"))->setText(QStringLiteral("pw"));
        ssl->setChecked(true);
        dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    });
    window.editWorlds();
    QCOMPARE(listed, QStringLiteral("taps   (.tfrc)"));
    QVERIFY(!verifyUsableWithoutSsl);
    QVERIFY(verifyUsableWithSsl);
    QVERIFY(newVerify);
    QVERIFY(newInTfrc);	// as for highlights, when there is a .tfrc
    QVERIFY(problem.contains(QStringLiteral("Another world")));

    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), QByteArray("/addworld -x taps example.org 2069\n"));
    AppSettings s;
    const QList<WorldDef> mine = Worlds::load(s);
    QCOMPARE(mine.size(), 1);
    QCOMPARE(mine.at(0).name, QStringLiteral("newmud"));
    QVERIFY(mine.at(0).ssl && mine.at(0).verifyCertificate);
    QCOMPARE(mine.at(0).password, QStringLiteral("pw"));
    QVERIFY(Worlds::allOptions(s).value(QStringLiteral("taps")).verifyCertificate);

    // open again: both listed, as saved
    int count = 0;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<WorldsDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        count = dlg->findChild<QListWidget *>()->count();
        dlg->reject();
    });
    window.editWorlds();
    QCOMPARE(count, 2);
    AppSettings().remove(QStringLiteral("worlds"));
    AppSettings().remove(QStringLiteral("worldOptions"));
}

// World › Add World, with a server that made its certificate itself, and
// World › Delete World.
void TestGui::addAndDeleteWorld()
{
    AppSettings().remove(QStringLiteral("worlds"));
    AppSettings().remove(QStringLiteral("worldOptions"));
    QTemporaryDir dir;
    Engine engine;	// not started: the settings are what's tested
    MainWindow window(&engine);
    window.setTfrcPath(dir.filePath(QStringLiteral("none")));
    window.show();

    // The steps run in turn, each when its window is up.
    QList<std::function<bool()>> steps;
    QTimer timer;
    connect(&timer, &QTimer::timeout, this, [&] {
        if (!steps.isEmpty()) {
            const auto step = steps.first();
            if (step() && !steps.isEmpty())
                steps.removeFirst();
        }
    });
    auto run = [&](QList<std::function<bool()>> todo, const std::function<void()> &start) {
        steps = todo;
        timer.start(20);
        QTimer::singleShot(30000, &timer, [&] {
            if (QWidget *w = QApplication::activeModalWidget())
                w->close();
        });
        start();
        timer.stop();
        return steps.isEmpty();
    };
    auto dialog = [] { return qobject_cast<AddWorldDialog *>(QApplication::activeModalWidget()); };
    auto fill = [](QDialog *d, const char *name, const QString &text) {
        d->findChild<QLineEdit *>(QLatin1String(name))->setText(text);
    };
    auto tick = [](QDialog *d, const char *name, bool on) {
        d->findChild<QCheckBox *>(QLatin1String(name))->setChecked(on);
    };
    // a question with this name: its text, and a click on the named button
    QString asked;
    bool richText = false;
    auto answer = [&](const char *box, const char *button) {
        return [&asked, &richText, box, button] {
            auto *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!b || b->objectName() != QLatin1String(box))
                return false;
            asked = b->text() + b->informativeText();
            richText = b->textFormat() == Qt::RichText;
            auto *p = b->findChild<QPushButton *>(QLatin1String(button));
            (p ? static_cast<QAbstractButton *>(p) : b->button(QMessageBox::Cancel))->click();
            return true;
        };
    };
    auto *add = window.findChild<QAction *>(QStringLiteral("addWorld"));
    QVERIFY(add);

    // without SSL: nothing is checked
    bool usableEmpty = true, usable = false, usableWithSpace = true, verifyUsable = true;
    QString problem;
    QVERIFY(run({[&] {
        auto *d = dialog();
        if (!d)
            return false;
        auto *button = d->findChild<QPushButton *>(QStringLiteral("add"));
        usableEmpty = button->isEnabled();
        verifyUsable = d->findChild<QCheckBox *>(QStringLiteral("verify"))->isEnabled();
        fill(d, "name", QStringLiteral("two words"));
        fill(d, "host", QStringLiteral("muck.example.org"));
        fill(d, "port", QStringLiteral("8888"));
        usableWithSpace = button->isEnabled();
        problem = d->findChild<QLabel *>(QStringLiteral("problem"))->text();
        fill(d, "name", QStringLiteral("plain"));
        fill(d, "character", QStringLiteral("bob"));
        fill(d, "password", QStringLiteral("pw"));
        tick(d, "passwordManager", false);
        usable = button->isEnabled();
        button->click();
        return true;
    }}, [&] { add->trigger(); }));
    QVERIFY(!usableEmpty && usable && !usableWithSpace && !verifyUsable);
    QVERIFY(problem.contains(QStringLiteral("spaces")));
    AppSettings s;
    QList<WorldDef> worlds = Worlds::load(s);
    QCOMPARE(worlds.size(), 1);
    QCOMPARE(worlds.at(0).host, QStringLiteral("muck.example.org"));
    QCOMPARE(worlds.at(0).port, QStringLiteral("8888"));
    QCOMPARE(worlds.at(0).character, QStringLiteral("bob"));
    QCOMPARE(worlds.at(0).password, QStringLiteral("pw"));
    QVERIFY(!worlds.at(0).ssl);

    if (QSslSocket::supportsSsl()) {
        QSslServer tls;
        QVERIFY(listenWithTestCertificate(&tls));
        auto secure = [&](const QString &name, const QString &port) {
            return [&, name, port] {
                auto *d = dialog();
                if (!d)
                    return false;
                fill(d, "name", name);
                fill(d, "host", QStringLiteral("127.0.0.1"));
                fill(d, "port", port);
                tick(d, "ssl", true);
                tick(d, "passwordManager", false);
                // on its own: it comes back only when all is answered
                QTimer::singleShot(0, d, [d] { d->findChild<QPushButton *>(QStringLiteral("add"))->click(); });
                return true;
            };
        };
        auto giveUp = [&] {
            auto *d = dialog();
            if (d)
                d->reject();
            return d != nullptr;
        };
        const QString port = QString::number(tls.serverPort());
        // self-signed: not trusted, then trusted
        QVERIFY(run({secure(QStringLiteral("own"), port), answer("certificateNotTrusted", "none"), giveUp},
                    [&] { add->trigger(); }));
        QCOMPARE(Worlds::load(s).size(), 1);
        QVERIFY2(asked.contains(QStringLiteral("made its certificate itself")), qPrintable(asked));
        QVERIFY2(asked.contains(QStringLiteral("self-signed")), qPrintable(asked));
        QVERIFY(Qt::mightBeRichText(asked) && richText);
        QVERIFY(run({secure(QStringLiteral("own"), port), answer("certificateNotTrusted", "goOn")},
                    [&] { add->trigger(); }));
        worlds = Worlds::load(s);
        QCOMPARE(worlds.size(), 2);
        QVERIFY(worlds.at(1).ssl && worlds.at(1).verifyCertificate);
        QCOMPARE(worlds.at(1).trustedCertificate,
                 QString::fromLatin1(QSslCertificate(QByteArray(TestCertificate))
                                         .digest(QCryptographicHash::Sha256).toHex()));
        // a port where nothing answers with SSL
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost));
        const QString closedPort = QString::number(closed.serverPort());
        closed.close();
        QVERIFY(run({secure(QStringLiteral("down"), closedPort), answer("certificateFailed", "goOn")},
                    [&] { add->trigger(); }));
        worlds = Worlds::load(s);
        QCOMPARE(worlds.size(), 3);
        QVERIFY(worlds.at(2).verifyCertificate && worlds.at(2).trustedCertificate.isEmpty());
    }

    // delete one: first not, then yes
    auto *menu = window.findChild<QMenu *>(QStringLiteral("deleteWorldMenu"));
    QVERIFY(menu);
    const int count = int(worlds.size());
    for (const char *button : {"none", "delete"}) {
        emit menu->aboutToShow();
        QCOMPARE(menu->actions().size(), count);
        QCOMPARE(menu->actions().at(0)->text(), QStringLiteral("plain..."));
        QVERIFY(run({answer("", button)}, [&] { menu->actions().at(0)->trigger(); }));
        QVERIFY(asked.contains(QStringLiteral("Delete plain?")));
        QCOMPARE(int(Worlds::load(s).size()), button[0] == 'n' ? count : count - 1);
    }
    for (const WorldDef &w : Worlds::load(s))
        QVERIFY(w.name != QStringLiteral("plain"));
    AppSettings().remove(QStringLiteral("worlds"));
    AppSettings().remove(QStringLiteral("worldOptions"));
}

// tf's status line shows under the tabs, a row for each of tf's.
void TestGui::statusLine()
{
    Engine engine;	// not started: the signal stands in for tf
    MainWindow window(&engine);
    window.show();
    auto *area = window.findChild<QWidget *>(QStringLiteral("statusLine"));
    QVERIFY(area);
    QVERIFY(!area->isVisible());	// nothing from tf yet
    StyledLine line;
    line.text = "___ taps ___ 12:34";
    emit engine.statusChanged(0, 1, line);
    QVERIFY(area->isVisible());
    QList<QLabel *> rows = area->findChildren<QLabel *>();
    QCOMPARE(rows.size(), 1);
    QVERIFY(rows.at(0)->text().contains(QStringLiteral("taps")));
    QVERIFY(rows.at(0)->text().contains(QStringLiteral("12:34")));
    // a long line doesn't widen the window
    const int width = window.width();
    line.text = QByteArray(2000, '_');
    emit engine.statusChanged(0, 1, line);
    QCOMPARE(window.width(), width);
    // two rows, then none
    emit engine.statusChanged(1, 2, line);
    QCOMPARE(area->findChildren<QLabel *>().size(), 2);
    emit engine.statusChanged(-1, 0, StyledLine());
    QVERIFY(!area->isVisible());
    QCOMPARE(area->findChildren<QLabel *>().size(), 0);
}

// Options › Macros: a macro made in the dialog shows in the Macros menu and
// on the button bar, runs in the current tab, and stops at a stop word.
void TestGui::macros()
{
    AppSettings().remove(QStringLiteral("macros"));
    Engine engine;	// not started: lines come from the signal
    MainWindow window(&engine);
    window.show();

    QString problem;
    bool delayUsable = false;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<MacrosDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        delayUsable = dlg->findChild<QDoubleSpinBox *>(QStringLiteral("delay"))->isEnabled();
        dlg->findChild<QPushButton *>(QStringLiteral("add"))->click();
        problem = dlg->findChild<QLabel *>(QStringLiteral("problem"))->text();	// no name yet
        dlg->findChild<QLineEdit *>(QStringLiteral("name"))->setText(QStringLiteral("walk"));
        dlg->findChild<QPlainTextEdit *>(QStringLiteral("commands"))->setPlainText(QStringLiteral("n\nn\ne"));
        dlg->findChild<QDoubleSpinBox *>(QStringLiteral("delay"))->setValue(0.2);
        dlg->findChild<QPlainTextEdit *>(QStringLiteral("stopWords"))->setPlainText(QStringLiteral("Bob"));
        dlg->findChild<QCheckBox *>(QStringLiteral("onButtonBar"))->setChecked(true);
        dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    });
    window.findChild<QAction *>(QStringLiteral("editMacros"))->trigger();
    QVERIFY(!delayUsable);	// nothing selected
    QVERIFY(!problem.isEmpty());
    AppSettings s;
    QCOMPARE(CommandMacros::load(s).size(), 1);

    auto *menu = window.findChild<QMenu *>(QStringLiteral("macroMenu"));
    auto *action = window.findChild<QAction *>(QStringLiteral("macro:walk"));
    QVERIFY(action);
    QVERIFY(menu->actions().contains(action));
    QVERIFY(window.findChild<QToolBar *>(QStringLiteral("commandButtons"))->actions().contains(action));
    auto *stop = window.findChild<QAction *>(QStringLiteral("stopMacro"));
    QVERIFY(!stop->isEnabled());

    // run it in the tf tab; a stop word ends it
    action->trigger();
    QVERIFY(action->isChecked());
    QVERIFY(stop->isEnabled());
    StyledLine bob;
    bob.text = "Bob arrives.";
    emit engine.lineReceived(QString(), bob);
    QVERIFY(!action->isChecked());
    QVERIFY(!stop->isEnabled());
    auto *tab = qobject_cast<WorldTab *>(window.findChild<QTabWidget *>()->widget(0));	// tf's
    QTRY_VERIFY(tab->output()->toPlainText().contains(
        QStringLiteral("% Macro walk stopped: \"Bob\" appeared (1 of 3 commands sent).")));

    // run again; Stop Macro ends it
    action->trigger();
    QVERIFY(stop->isEnabled());
    stop->trigger();
    QVERIFY(!action->isChecked());
    QVERIFY(tab->output()->toPlainText().contains(QStringLiteral("% Macro walk stopped (1 of 3")));

    // closing a world's tab stops its macro, and the note doesn't bring the tab back
    emit engine.worldEvent(QStringLiteral("mud"), Engine::Connecting);
    emit engine.worldEvent(QStringLiteral("mud"), Engine::Disconnected);
    auto *tabs = window.findChild<QTabWidget *>();
    const int mudIndex = tabs->currentIndex();
    QCOMPARE(qobject_cast<WorldTab *>(tabs->currentWidget())->world(), QStringLiteral("mud"));
    action->trigger();
    QVERIFY(action->isChecked());
    emit tabs->tabCloseRequested(mudIndex);
    QTest::qWait(900);	// longer than the whole macro would take
    for (int i = 0; i < tabs->count(); ++i)
        QVERIFY(qobject_cast<WorldTab *>(tabs->widget(i))->world() != QStringLiteral("mud"));
    QVERIFY(!stop->isEnabled());
    AppSettings().remove(QStringLiteral("macros"));
}

QTEST_MAIN(TestGui)
// Options > Watchfor Names: on by default; the look is kept.
void TestGui::watchforDialog()
{
    AppSettings().remove(QStringLiteral("watchfor"));
    Engine engine;	// not started: the setting is what's tested
    MainWindow window(&engine);
    window.show();

    bool onAtFirst = false, colourWhenOff = true;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<WatchforDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        auto *on = dlg->findChild<QCheckBox *>(QStringLiteral("watchforEnabled"));
        auto *colour = dlg->findChild<ColorButton *>(QStringLiteral("watchforColor"));
        onAtFirst = on->isChecked();
        on->setChecked(false);
        colourWhenOff = colour->isEnabled();
        on->setChecked(true);
        colour->setColor(1);
        dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    });
    window.findChild<QAction *>(QStringLiteral("editWatchfor"))->trigger();
    QVERIFY(onAtFirst);
    QVERIFY(!colourWhenOff);
    AppSettings s;
    const Watchfor w = Watchfor::load(s);
    QVERIFY(w.enabled);
    QCOMPARE(w.foreground, 1);
    s.remove(QStringLiteral("watchfor"));
}

// Options > Edit tfrc: tf's help beside the text, following the cursor;
// saving puts the changed ~/.tfrc in QtFugue's folder.
void TestGui::helpWindow()
{
    Engine engine;	// not started: only the window is tested
    MainWindow window(&engine);
    window.show();
    window.findChild<QAction *>(QStringLiteral("qtfugueHelp"))->trigger();
    auto *help = window.findChild<HelpWindow *>();
    QVERIFY(help && help->isVisible() && !help->isModal());
    QCOMPARE(help->page(), QStringLiteral("help.md"));
    QCOMPARE(help->windowTitle(), QStringLiteral("QtFugue help"));
    auto *text = help->findChild<QTextBrowser *>(QStringLiteral("helpPage"));
    QVERIFY(QTest::qWaitForWindowExposed(help));

    // a link to a heading, one to the other page, and back
    emit text->anchorClicked(QUrl(QStringLiteral("#the-status-line")));
    const int at = text->verticalScrollBar()->value();
    QVERIFY(at > 0);
    QCOMPARE(text->cursorForPosition(QPoint(20, 12)).block().text(), QStringLiteral("The status line"));
    emit text->anchorClicked(QUrl(QStringLiteral("scripting.md#patterns")));
    QCOMPARE(help->page(), QStringLiteral("scripting.md"));
    QVERIFY(text->verticalScrollBar()->value() > 0);
    help->findChild<QPushButton *>(QStringLiteral("helpBack"))->click();
    QCOMPARE(help->page(), QStringLiteral("help.md"));
    QCOMPARE(text->verticalScrollBar()->value(), at);
    window.findChild<QAction *>(QStringLiteral("scriptingGuide"))->trigger();
    QCOMPARE(help->page(), QStringLiteral("scripting.md"));
    QCOMPARE(window.findChildren<HelpWindow *>().size(), 1);	// the same window

    auto *find = help->findChild<QLineEdit *>(QStringLiteral("helpFind"));
    find->setText(QStringLiteral("/substitute"));
    QTest::keyClick(find, Qt::Key_Return);
    QCOMPARE(text->textCursor().selectedText(), QStringLiteral("/substitute"));
    QVERIFY(help->isVisible());	// Enter finds; it doesn't close the window

    // every link in both pages leads somewhere
    for (const QString &page : {QStringLiteral("help.md"), QStringLiteral("scripting.md")}) {
        QVERIFY(help->showPage(page));
        QStringList links;
        for (QTextBlock b = text->document()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().isAnchor())
                    links << it.fragment().charFormat().anchorHref();
        QVERIFY(links.size() > 10);
        // laid out in order, nothing on top of anything else or squeezed away
        auto *layout = text->document()->documentLayout();
        qreal bottom = 0;
        for (QTextBlock b = text->document()->begin(); b.isValid(); b = b.next()) {
            if (b.text().isEmpty() || QTextCursor(b).currentTable())
                continue;
            const QRectF r = layout->blockBoundingRect(b);
            QVERIFY2(r.top() >= bottom - 1 && r.height() > 5, qPrintable(page + QLatin1String(": ") + b.text()));
            bottom = r.bottom();
        }
        QVERIFY(!text->toPlainText().contains(QLatin1String("Bob\\|")));	// Markdown's escape
        for (const QString &link : std::as_const(links)) {
            const QUrl url(link);
            if (!url.scheme().isEmpty())
                continue;
            QVERIFY2(help->showPage(url.path().isEmpty() ? page : url.path(), url.fragment()),
                     qPrintable(page + QLatin1String(": ") + link));
        }
    }
    QVERIFY(!help->showPage(QStringLiteral("nothing.md")));
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    if (!shot.isEmpty()) {
        for (const char *at : {"the-window", "highlights", "triggers"}) {
            help->showPage(qstrcmp(at, "triggers") ? QStringLiteral("help.md") : QStringLiteral("scripting.md"),
                           QString::fromLatin1(at));
            QVERIFY(help->grab().save(QString(shot).replace(
                QLatin1String(".png"), QStringLiteral("-help-%1.png").arg(QLatin1String(at)))));
        }
    }
}

void TestGui::editingKeys()
{
    TfStyle style;
    InputFormats formats;
    WorldTab tab(QStringLiteral("editingtest"), &style, &formats);
    tab.show();
    InputBox *in = tab.input();
    in->setFocus();
#ifdef Q_OS_MACOS
    const auto control = Qt::MetaModifier;
    const bool mac = true;
#else
    const auto control = Qt::ControlModifier;
    const bool mac = false;
#endif
    auto press = [&](Qt::Key key, Qt::KeyboardModifiers mods) { QTest::keyClick(in, key, mods); };
    // text and cursor ("|") after each key
    auto now = [&] { return in->toPlainText().insert(in->textCursor().position(), QLatin1Char('|')); };
    auto set = [&](const QString &text) {
        in->setPlainText(QString(text).remove(QLatin1Char('|')));
        QTextCursor c = in->textCursor();
        c.setPosition(int(text.indexOf(QLatin1Char('|'))));
        in->setTextCursor(c);
    };
    const struct {
        Qt::Key key;
        Qt::KeyboardModifiers mods;
        const char *before, *after;
    } cases[] = {
        {Qt::Key_A, control, "page Bob=hi|", "|page Bob=hi"},
        {Qt::Key_E, control, "pa|ge Bob=hi", "page Bob=hi|"},
        {Qt::Key_U, control, "page Bob=|hi", "|hi"},
        {Qt::Key_U, control, "|hi", "|hi"},
        {Qt::Key_K, control, "page| Bob=hi", "page|"},
        {Qt::Key_W, control, "page Bob=hi |there", "page |there"},
        {Qt::Key_B, control, "page|", "pag|e"},
        {Qt::Key_D, control, "pa|ge", "pa|e"},
        {Qt::Key_D, control, "page|", "page|"},
        {Qt::Key_T, control, "pgae|", "pgea|"},
        {Qt::Key_T, control, "p|age", "ap|ge"},
        {Qt::Key_T, control, "|", "|"},
        {Qt::Key_B, Qt::AltModifier, "page Bob=|hi", "page |Bob=hi"},
        {Qt::Key_F, Qt::AltModifier, "page| Bob=hi", "page Bob|=hi"},
        {Qt::Key_D, Qt::AltModifier, "page| Bob=hi", "page|=hi"},
        {Qt::Key_Backspace, Qt::AltModifier, "page Bob=|hi", "page |hi"},
        // a box of several lines is one text
        {Qt::Key_A, control, "one\ntwo|", "|one\ntwo"},
        {Qt::Key_E, control, "o|ne\ntwo", "one\ntwo|"},
        {Qt::Key_U, control, "one\ntw|o", "|o"},
    };
    for (const auto &c : cases) {
        if (mac && c.mods == Qt::AltModifier && c.key != Qt::Key_Backspace)
            continue;	// there they type a character
        set(QString::fromLatin1(c.before));
        press(c.key, c.mods);
        const QString got = now(), want = QString::fromLatin1(c.after);
        const QString what = QStringLiteral("%1 in \"%2\": \"%3\"")
                                 .arg(QKeySequence(c.mods | c.key).toString(), QString::fromLatin1(c.before), got);
        QVERIFY2(got == want, qPrintable(what));
    }
    set(QStringLiteral("look here|"));
    press(Qt::Key_U, control);
    in->undo();
    QCOMPARE(in->toPlainText(), QStringLiteral("look here"));

    // the same in the whole window, where menus and buttons have keys too
    Engine engine;
    MainWindow window(&engine);
    window.show();
    in = qobject_cast<WorldTab *>(window.findChild<QTabWidget *>()->widget(0))->input();
    in->setFocus();
    QTest::keyClicks(in, QStringLiteral("/echo hi"));
    press(Qt::Key_A, control);
    QCOMPARE(now(), QStringLiteral("|/echo hi"));
    press(Qt::Key_E, control);
    press(Qt::Key_U, control);
    QCOMPARE(now(), QStringLiteral("|"));
    emit in->customContextMenuRequested(QPoint(2, 2));
    QWidget *menu = QApplication::activePopupWidget();
    QVERIFY(menu);
#ifndef Q_OS_MACOS
    const auto all = menu->findChild<QAction *>(QStringLiteral("select-all"));
    QVERIFY(all && !all->text().contains(QLatin1String("Ctrl")));	// it isn't Ctrl+A any more
#endif
    menu->close();
}

void TestGui::whisperAndPage()
{
    TfStyle style;
    InputFormats formats;
    WorldTab tab(QStringLiteral("whispertest"), &style, &formats);
    tab.resize(700, 400);
    tab.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tab));
    QStringList sent;
    connect(&tab, &WorldTab::lineEntered, this, [&](const QString &, const QString &l) { sent << l; });
    StyledLine l;
    l.text = "Ann waves to Bob.";
    tab.appendLine(l, false);
    QPlainTextEdit *out = tab.output();
    auto choose = [&](int column, const char *item) {
        QTextCursor c(out->document()->lastBlock());
        c.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, column);
        const QPoint at = out->cursorRect(c).center();
        QTest::mouseDClick(out->viewport(), Qt::LeftButton, {}, at);
        emit out->customContextMenuRequested(at);
        QWidget *menu = QApplication::activePopupWidget();
        QAction *a = menu ? menu->findChild<QAction *>(QString::fromLatin1(item)) : nullptr;
        const QString text = a ? a->text() : QString();
        if (a)
            a->trigger();
        if (menu)
            menu->close();
        return text;
    };
    QTest::keyClicks(tab.input(), QStringLiteral("hi"));	// typed before the name was chosen
    QCOMPARE(choose(1, "whisperTo"), QStringLiteral("&Whisper to Ann"));
    QCOMPARE(tab.mode(), InputFormats::Whisper);
    QCOMPARE(tab.target(), QStringLiteral("Ann"));
    QTest::keyClick(tab.input(), Qt::Key_Return);
    QCOMPARE(sent, QStringList{QStringLiteral("whisper Ann=hi")});
    QCOMPARE(choose(14, "pageTo"), QStringLiteral("&Page Bob"));
    typeLine(&tab, QStringLiteral("lunch?"));
    QCOMPARE(sent.last(), QStringLiteral("page Bob=lunch?"));

    // several words aren't a name, and tf's own tab has nobody to page
    out->selectAll();
    emit out->customContextMenuRequested(QPoint(5, 5));
    QWidget *menu = QApplication::activePopupWidget();
    QVERIFY(menu && menu->findChild<QAction *>(QStringLiteral("highlightText")));
    QVERIFY(!menu->findChild<QAction *>(QStringLiteral("pageTo")));
    menu->close();
    WorldTab console(QString(), &style, &formats);
    console.show();
    console.appendLine(l, false);
    QTextCursor c(console.output()->document()->lastBlock());
    c.select(QTextCursor::WordUnderCursor);
    console.output()->setTextCursor(c);
    emit console.output()->customContextMenuRequested(QPoint(5, 5));
    menu = QApplication::activePopupWidget();
    QVERIFY(menu && !menu->findChild<QAction *>(QStringLiteral("whisperTo")));
    menu->close();
}

void TestGui::themes()
{
    AppSettings().remove(QStringLiteral("window/theme"));
    const QPalette desktop = QApplication::palette();
    const QString desktopStyle = QApplication::style()->name();
    QVERIFY(QDir().mkpath(Theme::directory()));
    const QString path = Theme::directory() + QStringLiteral("/Mine.theme");
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("; my colours\nbase=Light\nbackground=#fff8e7\ncolor1=#aa0000\nwindow=#e8dcc0\nlink=nonsense\n");
    }
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    {
        Engine engine;	// not started: only the window is tested
        MainWindow window(&engine);
        window.show();
        auto *tab = qobject_cast<WorldTab *>(window.findChild<QTabWidget *>()->widget(0));
        StyledLine red;	// tf's attributes, as a server's colours arrive
        red.text = "red text";
        red.lineAttr = fgcolor2attr(1);
        tab->appendLine(red, false);
        StyledLine yellow;
        yellow.text = "yellow text";
        yellow.lineAttr = fgcolor2attr(11);
        tab->appendLine(yellow, false);
        StyledLine rgb;
        rgb.text = "pale text";
        rgb.lineAttr = fgcolor2attr(256);
        rgb.colors = {qRgb(0xee, 0xee, 0xdd)};
        tab->appendLine(rgb, false);
        StyledLine link;
        link.text = "see https://example.org/ now";
        tab->appendLine(link, false);
        auto colours = [&] {
            return QList<QColor>{colorOf(tab, QStringLiteral("red text")),
                                 colorOf(tab, QStringLiteral("yellow text")),
                                 colorOf(tab, QStringLiteral("pale text")),
                                 colorOf(tab, QStringLiteral("see ")),
                                 colorOf(tab, QStringLiteral("https")),
                                 tab->output()->palette().color(QPalette::Base)};
        };
        const QList<QColor> classic{0xcd0000, 0xffff00, 0xeeeedd, 0xd0d0d0, 0x87d7ff, 0x101010};
        QCOMPARE(colours(), classic);	// as sent, in xterm's colours
        window.findChild<QAction *>(QStringLiteral("qtfugueHelp"))->trigger();

        auto *menu = window.findChild<QMenu *>(QStringLiteral("themeMenu"));
        auto choose = [&](const QString &name) {
            emit menu->aboutToShow();
            const auto actions = menu->actions();
            for (QAction *a : actions) {
                if (a->text() == name) {
                    a->trigger();
                    QCoreApplication::processEvents();	// Qt tells the widgets then
                    emit menu->aboutToShow();
                    return true;
                }
            }
            return false;
        };
        auto luminance = [](const QColor &c) { return qGray(c.rgb()); };
        const auto themes = Theme::all();
        QCOMPARE(themes.size(), 7);
        for (const Theme &t : themes) {
            QVERIFY(choose(t.name));
            const QList<QColor> got = colours();
            QCOMPARE(got.last(), t.background);
            QCOMPARE(got.at(3), t.foreground);
            if (t.legible)
                for (int i = 0; i < 5; ++i)	// nothing lost against the background
                    QVERIFY2(qAbs(luminance(got.at(i)) - luminance(t.background)) > 60,
                             qPrintable(t.id + QLatin1Char(' ') + QString::number(i)));
            if (t.window.isValid()) {
                QCOMPARE(QApplication::palette().color(QPalette::Window), t.window);
                QCOMPARE(tab->input()->palette().color(QPalette::Base), t.input);
                QCOMPARE(tab->input()->palette().color(QPalette::Text), t.windowText);
            }
            QCOMPARE(AppSettings().value(QStringLiteral("window/theme")).toString(), t.id);
            QVERIFY(tab->linkAt(QPoint()) == QUrl());
            if (!shot.isEmpty())
                QVERIFY(window.grab().save(QString(shot).replace(
                    QLatin1String(".png"), QStringLiteral("-theme-%1.png").arg(QString(t.id).remove(QLatin1Char(' '))))));
        }
        // the file: its own colours over Light's, and nonsense ignored
        const Theme mine = Theme::find(QStringLiteral("Mine")), light = Theme::find(QStringLiteral("Light"));
        QCOMPARE(mine.background, QColor(0xfff8e7));
        QCOMPARE(mine.ansi[1], QColor(0xaa0000));
        QCOMPARE(mine.window, QColor(0xe8dcc0));
        QCOMPARE(mine.link, light.link);
        QCOMPARE(mine.foreground, light.foreground);

        // the warning colour comes and goes in any theme
        tab->input()->setPlainText(QString(2000, QLatin1Char('x')));
        const QColor warning = tab->input()->palette().color(QPalette::Text);
        QVERIFY(choose(QStringLiteral("Dark")));
        QVERIFY(tab->input()->palette().color(QPalette::Text) != warning);
        QVERIFY(tab->input()->palette().color(QPalette::Text) != QApplication::palette().color(QPalette::Text));
        tab->input()->clear();
        QCOMPARE(tab->input()->palette().color(QPalette::Text), QApplication::palette().color(QPalette::Text));

        // and back: everything as it was
        QVERIFY(choose(QStringLiteral("Classic")));
        QCOMPARE(colours(), classic);
        QCOMPARE(QApplication::palette().color(QPalette::Window), desktop.color(QPalette::Window));
        QCOMPARE(QApplication::palette().color(QPalette::Text), desktop.color(QPalette::Text));
        QCOMPARE(QApplication::style()->name(), desktopStyle);

        // a full tab changes in reasonable time
        for (int i = 0; i < WorldTab::MaxLines; ++i)
            tab->appendLine(i % 3 ? red : link, false);
        QElapsedTimer timer;
        timer.start();
        QVERIFY(choose(QStringLiteral("Light")));
        qInfo("%d lines changed theme in %lld ms", WorldTab::MaxLines, timer.elapsed());
    }
    {
        Engine engine;	// the next run has it from the start
        MainWindow window(&engine);
        QCOMPARE(QApplication::palette().color(QPalette::Window),
                 Theme::find(QStringLiteral("Light")).window);
    }
    QVERIFY(QFile::remove(path));
    AppSettings().remove(QStringLiteral("window/theme"));
    Theme::find(QString()).applyToApplication();
}

void TestGui::hotKeys()
{
    using Used = HotKeyEdit::Used;
    const QList<Used> used{{QKeySequence(Qt::Key_F1), QStringLiteral("QtFugue Help")}};
    auto problem = [&](const char *key) { return HotKeyEdit::problem(QKeySequence(QLatin1String(key)), used); };
    for (const char *ok : {"", "F5", "Shift+F5", "Ctrl+G", "Alt+1", "Ctrl+Shift+A", "Num+8", "Num++"})
        QVERIFY2(problem(ok).isEmpty(), ok);
    for (const char *bad : {"A", "Shift+A", "8", "Return", "Up", "Esc", "Shift+Home", "Space"})
        QVERIFY2(problem(bad).contains(QLatin1String("is for typing")), bad);
    QCOMPARE(problem("F1"), QStringLiteral("F1 is already used for QtFugue Help."));

    // as this system writes it: a Mac has a sign for Ctrl
    auto shown = [](const char *key) {
        return QKeySequence(QLatin1String(key)).toString(QKeySequence::NativeText);
    };

    // ---- the dialog ----
    QList<CommandButton> buttons{{QStringLiteral("wa"), QStringLiteral("wa")},
                                 {QStringLiteral("north"), QStringLiteral("go north")}};
    {
        ButtonsDialog dlg(buttons, used, {QStringLiteral("alpha")});
        dlg.show();
        auto *table = dlg.findChild<QTableWidget *>();
        auto *key = dlg.findChild<HotKeyEdit *>(QStringLiteral("key"));
        auto *why = dlg.findChild<QLabel *>(QStringLiteral("problem"));
        QVERIFY(!key->isEnabled());	// no button selected
        table->setCurrentCell(0, 0);
        key->setFocus();
        QTest::keyClick(key, Qt::Key_F5);
        QCOMPARE(table->item(0, 2)->text(), QStringLiteral("F5"));
        QTest::keyClick(key, Qt::Key_F6, Qt::ControlModifier);	// replaces it, at once
        QCOMPARE(table->item(0, 2)->text(), shown("Ctrl+F6"));
        table->setCurrentCell(1, 0);
        QVERIFY(key->keySequence().isEmpty());
        QTest::keyClick(key, Qt::Key_F6, Qt::ControlModifier);
        QVERIFY(why->text().contains(QStringLiteral("the button wa")));
        QTest::keyClick(key, Qt::Key_8, Qt::KeypadModifier);
        QVERIFY2(why->text().isEmpty(), qPrintable(why->text()));
        // the field's cross takes the key away
        auto *clear = key->findChild<QAction *>(QStringLiteral("_q_qlineeditclearaction"));
        QVERIFY(clear);
        clear->trigger();
        QVERIFY(table->item(1, 2)->text().isEmpty());
        QTest::keyClick(key, Qt::Key_8, Qt::KeypadModifier);
        QCOMPARE(table->item(1, 2)->text(), shown("Num+8"));
        const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
        if (!shot.isEmpty())
            QTest::qWait(400);	// the cross fades in
        if (!shot.isEmpty())
            QVERIFY(dlg.grab().save(QString(shot).replace(QLatin1String(".png"), QLatin1String("-buttons.png"))));
        buttons = dlg.buttons();
        QCOMPARE(buttons.at(0).key, QStringLiteral("Ctrl+F6"));
        QCOMPARE(buttons.at(1).key, QStringLiteral("Num+8"));
    }

    // ---- kept, and pressed from the input box ----
    CommandMacro macro;
    macro.name = QStringLiteral("walk");
    macro.commands = QStringLiteral("look");
    macro.key = QStringLiteral("Alt+G");
    {
        AppSettings s;
        CommandButtons::save(s, buttons);
        QVERIFY(CommandButtons::load(s) == buttons);
        CommandMacros::save(s, {macro});
        QVERIFY(CommandMacros::load(s).value(0) == macro);
    }
    {
        Engine engine;
        MainWindow window(&engine);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        InputBox *in = qobject_cast<WorldTab *>(window.findChild<QTabWidget *>()->widget(0))->input();
        in->setFocus();
        int wa = 0, north = 0, walk = 0;
        auto count = [&](const char *name, int *n) {
            auto *a = window.findChild<QAction *>(QLatin1String(name));
            if (a)
                connect(a, &QAction::triggered, this, [n] { ++*n; });
            return a != nullptr;
        };
        QVERIFY(count("button:wa", &wa) && count("button:north", &north) && count("macro:walk", &walk));
        for (int pass = 1; pass <= 2; ++pass) {
            QTest::keyClick(in, Qt::Key_F6, Qt::ControlModifier);
            QTest::keyClick(in, Qt::Key_8, Qt::KeypadModifier);
            QTest::keyClick(in, Qt::Key_G, Qt::AltModifier);
            QCOMPARE(wa, pass);
            QCOMPARE(north, pass);
            QCOMPARE(walk, pass);
            window.findChild<QToolBar *>(QStringLiteral("commandButtons"))->hide();	// still work
        }
        QVERIFY(in->toPlainText().isEmpty());
        QTest::keyClick(in, '8');	// the main keyboard's still types
        QTest::keyClick(in, '5', Qt::KeypadModifier);	// and a pad key no button has
        QCOMPARE(in->toPlainText(), QStringLiteral("85"));

        // keys in use are refused when a macro or button wants them
        auto refused = [&](const char *action, auto choose) {
            QString why;
            QTimer::singleShot(0, &window, [&] {
                auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dlg)
                    return;
                choose(dlg);
                why = dlg->findChild<QLabel *>(QStringLiteral("problem"))->text();
                dlg->reject();
            });
            if (action)
                window.findChild<QAction *>(QLatin1String(action))->trigger();
            return why;
        };
        for (const auto &c : {std::pair<const char *, const char *>{"Ctrl+F6", "the button wa"},
                              {"F1", "QtFugue Help"}, {"Ctrl+2", "Say"},
#ifdef Q_OS_MACOS	// no letters open menus; the Control key edits
                              {"Meta+A", "editing"}, {"Meta+Tab", "Next Tab"}, {"Ctrl+?", "QtFugue Help"},
#else
                              {"Alt+O", "the Options menu"}, {"Ctrl+A", "editing"},
#endif
                              {"Ctrl+Left", "editing"}, {"Ctrl+.", "Stop Macro"}}) {
            const QString why = refused("editMacros", [&](QDialog *dlg) {
                dlg->findChild<HotKeyEdit *>(QStringLiteral("key"))->setKeySequence(QKeySequence(QLatin1String(c.first)));
            });
            QVERIFY2(why.contains(QLatin1String(c.second)), qPrintable(QLatin1String(c.first) + QLatin1String(": ") + why));
        }
        QVERIFY(refused("editMacros", [](QDialog *) {}).isEmpty());	// its own key is fine
    }
    AppSettings s;
    s.remove(QStringLiteral("buttons"));
    s.remove(QStringLiteral("macros"));
}

// Buttons and macros for one world: seen in its tab only, where their keys go
// before those of the ones for all worlds.
void TestGui::worldButtons()
{
    // in the dialog: a key may be used again for another world
    {
        ButtonsDialog dlg({{"all", "all", "F5"}, {"one", "one", "F5", "alpha"}, {"two", "two", "F5", "beta"}},
                          {}, {QStringLiteral("default"), QStringLiteral("alpha"), QStringLiteral("beta")});
        dlg.show();
        auto *table = dlg.findChild<QTableWidget *>();
        auto *world = dlg.findChild<WorldCombo *>(QStringLiteral("world"));
        auto *why = dlg.findChild<QLabel *>(QStringLiteral("problem"));
        QVERIFY(!world->isEnabled());	// no button selected
        QCOMPARE(world->count(), 3);	// all worlds, alpha, beta
        table->setCurrentCell(1, 0);
        QCOMPARE(world->world(), QStringLiteral("alpha"));
        QVERIFY2(why->text().isEmpty(), qPrintable(why->text()));
        world->setWorld(QStringLiteral("BETA"));
        QVERIFY(why->text().contains(QStringLiteral("the button two")));
        world->setWorld(QString());
        QVERIFY(why->text().contains(QStringLiteral("the button all")));
        QVERIFY(dlg.buttons().at(1).world.isEmpty());
        world->setEditText(QStringLiteral("gamma"));	// one not defined yet
        QVERIFY(why->text().isEmpty());
        QCOMPARE(dlg.buttons().at(1).world, QStringLiteral("gamma"));
        QCOMPARE(dlg.buttons().at(2).world, QStringLiteral("beta"));
        table->setCurrentCell(2, 0);	// and the picker follows
        QCOMPARE(world->world(), QStringLiteral("beta"));
        const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
        if (!shot.isEmpty())
            QVERIFY(dlg.grab().save(QString(shot).replace(QLatin1String(".png"), QLatin1String("-world-buttons.png"))));
    }

    CommandMacro walk, other;
    walk.name = other.name = QStringLiteral("walk");	// the same name, in two worlds
    walk.commands = other.commands = QStringLiteral("look");
    walk.onButtonBar = true;
    walk.world = QStringLiteral("Alpha");	// case doesn't matter
    walk.key = QStringLiteral("F6");
    other.world = QStringLiteral("beta");
    QVERIFY(CommandMacros::problem({walk, other}, 0).isEmpty());
    CommandMacro everywhere = other;
    everywhere.world.clear();
    QVERIFY(!CommandMacros::problem({walk, everywhere}, 0).isEmpty());
    {
        MacrosDialog dlg({walk, other}, std::make_unique<TfStyle>().get(), {}, {QStringLiteral("beta")});
        QCOMPARE(dlg.findChild<WorldCombo *>(QStringLiteral("world"))->world(), QStringLiteral("Alpha"));
        QCOMPARE(dlg.macros().at(0), walk);
    }
    {
        AppSettings s;
        const QList<CommandButton> buttons{{"all", "all", "F5"}, {"one", "one", "F5", "alpha"}};
        CommandButtons::save(s, buttons);
        QVERIFY(CommandButtons::load(s) == buttons);
        CommandMacros::save(s, {walk, other});
        QVERIFY(CommandMacros::load(s) == (QList<CommandMacro>{walk, other}));
    }
    {
        Engine engine;	// not started: lines come from the signal
        MainWindow window(&engine);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        StyledLine line;
        line.text = "hello";
        emit engine.lineReceived(QStringLiteral("alpha"), line);
        emit engine.lineReceived(QStringLiteral("beta"), line);
        auto *tabs = window.findChild<QTabWidget *>();
        auto show = [&](const QString &world) {
            for (int i = 0; i < tabs->count(); ++i)
                if (qobject_cast<WorldTab *>(tabs->widget(i))->world() == world)
                    tabs->setCurrentIndex(i);
            return qobject_cast<WorldTab *>(tabs->currentWidget())->world() == world;
        };
        auto *all = window.findChild<QAction *>(QStringLiteral("button:all"));
        auto *one = window.findChild<QAction *>(QStringLiteral("button:one"));
        QAction *walks[2] = {};	// alpha's, beta's
        const auto macros = window.findChildren<QAction *>(QStringLiteral("macro:walk"));
        QCOMPARE(macros.size(), 2);
        std::copy(macros.begin(), macros.end(), walks);
        int alls = 0, ones = 0, runs = 0;
        connect(all, &QAction::triggered, this, [&] { ++alls; });
        connect(one, &QAction::triggered, this, [&] { ++ones; });
        connect(walks[0], &QAction::triggered, this, [&] { ++runs; });
        auto press = [&](Qt::Key k) {
            QTest::keyClick(qobject_cast<WorldTab *>(tabs->currentWidget())->input(), k);
        };

        QVERIFY(show(QString()));	// tf's own tab
        QVERIFY(all->isVisible() && !one->isVisible() && !walks[0]->isVisible() && !walks[1]->isVisible());
        QVERIFY(show(QStringLiteral("alpha")));
        QVERIFY(all->isVisible() && one->isVisible() && walks[0]->isVisible() && !walks[1]->isVisible());
        QVERIFY(one->toolTip().contains(QLatin1String("F5")) && !all->toolTip().contains(QLatin1String("F5")));
        press(Qt::Key_F5);	// its own button's
        press(Qt::Key_F6);
        QCOMPARE(ones, 1);
        QCOMPARE(alls, 0);
        QCOMPARE(runs, 1);
        QVERIFY(walks[0]->isChecked());	// running there
        QVERIFY(show(QStringLiteral("beta")));
        QVERIFY(all->isVisible() && !one->isVisible() && !walks[0]->isVisible() && walks[1]->isVisible());
        QVERIFY(!walks[1]->isChecked());
        press(Qt::Key_F5);
        press(Qt::Key_F6);	// nobody's here
        QCOMPARE(ones, 1);
        QCOMPARE(alls, 1);
        QCOMPARE(runs, 1);
        QVERIFY(show(QStringLiteral("alpha")));
        press(Qt::Key_F5);
        QCOMPARE(ones, 2);
        // and the bar itself has them
        auto *bar = window.findChild<QToolBar *>(QStringLiteral("commandButtons"));
        QTRY_VERIFY(bar->widgetForAction(one)->isVisible() && bar->widgetForAction(walks[0])->isVisible());
        QVERIFY(bar->widgetForAction(one)->geometry().right() < bar->widgetForAction(walks[0])->geometry().left());
        QVERIFY(show(QStringLiteral("beta")));
        QTRY_VERIFY(!bar->widgetForAction(one)->isVisible() && !bar->widgetForAction(walks[0])->isVisible());
        QVERIFY(bar->widgetForAction(all)->isVisible());
        QVERIFY(show(QStringLiteral("alpha")));
        QTRY_VERIFY(bar->widgetForAction(one)->isVisible());
        const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
        if (!shot.isEmpty())
            QVERIFY(window.grab().save(QString(shot).replace(QLatin1String(".png"), QLatin1String("-world-tab.png"))));
    }
    AppSettings s;
    s.remove(QStringLiteral("buttons"));
    s.remove(QStringLiteral("macros"));
    s.remove(QStringLiteral("session"));
}

// What another QtFugue saves is taken over, without disturbing who is typing;
// and a dialog doesn't save over it unasked.  The files are changed as by
// another program, not through QSettings, which shares what one program sets.
void TestGui::anotherCopy()
{
    if (m_tfRan)
        QSKIP("tf ran already: ctest's \"copies\" runs this by itself");
    for (const char *group : {"buttons", "macros", "highlights", "worlds", "worldOptions", "text", "window", "sound"})
        AppSettings().remove(QLatin1String(group));
    auto read = [](const QString &path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    auto write = [](const QString &path, const QByteArray &bytes) {
        QSaveFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
    };
    const QString conf = Paths::settingsFile();
    QTemporaryDir dir;
    const QString tfrc = dir.filePath(QStringLiteral(".tfrc")), mine = dir.filePath(QStringLiteral("own-tfrc"));
    const QByteArray first = "/addworld taps example.org 2069\n"
                             "/def -F -p6 -mregexp -aCred -t'^old ' old_colour\n";
    QVERIFY(write(tfrc, first));
    Engine engine;
    MainWindow window(&engine);
    window.setTfrcPath(tfrc, mine);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    engine.start(QStringLiteral(TF_LIB_DIR), tfrc, false);
    window.followSettings();
    auto *tabs = window.findChild<QTabWidget *>();
    auto *console = qobject_cast<WorldTab *>(tabs->widget(0));
    auto worldListed = [&window](const QString &name) {
        for (const QAction *a : window.findChildren<QAction *>())
            if (a->text() == name)
                return true;
        return false;
    };
    QTRY_VERIFY(worldListed(QStringLiteral("taps")));
    StyledLine line;
    line.text = "hello";
    emit engine.lineReceived(QStringLiteral("alpha"), line);
    tabs->setCurrentIndex(1);
    auto *tab = qobject_cast<WorldTab *>(tabs->currentWidget());
    QTest::keyClicks(tab->input(), QStringLiteral("half a thought"));
    QTextCursor c = tab->input()->textCursor();
    c.setPosition(4);
    tab->input()->setTextCursor(c);
    QWidget *focus = QApplication::focusWidget();

    // the other one saves a button, a macro, a highlight, options, and makes
    // QtFugue's own tfrc from the one both have read
    const QByteArray theirs = read(conf) + "\n[buttons]\n1\\label=wave\n1\\command=wave\nsize=1\n"
        "[macros]\n1\\name=walk\n1\\commands=north\n1\\onButtonBar=true\nsize=1\n"
        "[highlights]\n1\\pattern=seen\n1\\foreground=3\nsize=1\n"
        "[text]\nutf8=true\n[window]\ntheme=solarized-dark\nhoverText=false\n[sound]\nmuted=true\nvolume=50\n"
        "[worlds]\n1\\name=gamma\n1\\host=gamma.example\n1\\port=1\nsize=1\n";
    QVERIFY(write(conf, theirs));
    QVERIFY(write(mine, "/addworld beta beta.example 4201\n/def -F -p6 -mregexp -aCblue -t'^new ' new_colour\n"
                        "/echo RUN TWICE\n"));
    QTRY_VERIFY(window.findChild<QAction *>(QStringLiteral("button:wave")));
    QVERIFY(window.findChild<QAction *>(QStringLiteral("macro:walk")));
    QVERIFY(engine.utf8());
    QVERIFY(window.findChild<QAction *>(QStringLiteral("sendUtf8"))->isChecked());
    QVERIFY(!window.findChild<QAction *>(QStringLiteral("showHoverText"))->isChecked());
    QVERIFY(window.findChild<SoundPlayer *>()->muted());
    QCOMPARE(window.findChild<SoundPlayer *>()->volume(), 50);
    QTRY_VERIFY(worldListed(QStringLiteral("beta")) && worldListed(QStringLiteral("gamma")));
    QTRY_VERIFY(!worldListed(QStringLiteral("taps")));
    // tf has the new highlights, and not the old; the other lines weren't run
    engine.runCommand(QStringLiteral("/eval /echo HAS $[ismacro('new_colour')>0] $[ismacro('old_colour')>0] $[ismacro('qtfugue_hl_1')>0]"));
    QTRY_VERIFY2(console->output()->toPlainText().contains(QLatin1String("HAS 1 0 1")),
                 qPrintable(console->output()->toPlainText().right(600)));
    QCOMPARE(console->output()->toPlainText().count(QLatin1String("was changed elsewhere")), 1);
    QVERIFY(!console->output()->toPlainText().contains(QLatin1String("RUN TWICE")));
    // nobody was interrupted
    QCOMPARE(tab->input()->toPlainText(), QStringLiteral("half a thought"));
    QCOMPARE(tab->input()->textCursor().position(), 4);
    QCOMPARE(tabs->currentWidget(), tab);
    QCOMPARE(QApplication::focusWidget(), focus);
    QVERIFY(!QApplication::activeModalWidget());
    // and nothing was saved here, which the other one would answer in turn
    QTest::qWait(700);
    QCOMPARE(read(conf), theirs);

    // changed while a dialog is open
    bool asked = false, kept = false;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<ButtonsDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        dlg->findChild<QTableWidget *>()->item(0, 0)->setText(QStringLiteral("mine"));
        QByteArray changed = theirs;
        QVERIFY(write(conf, changed.replace("label=wave", "label=other")));
        auto *ok = dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        QTimer::singleShot(0, this, [&, dlg] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            asked = true;
            const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
            if (!shot.isEmpty())
                box->grab().save(QString(shot).replace(QLatin1String(".png"), QLatin1String("-changed.png")));
            QCOMPARE(box->defaultButton()->objectName(), QStringLiteral("goBack"));
            QTimer::singleShot(0, this, [&, dlg] {	// back in the dialog, with what was typed
                QVERIFY(QApplication::activeModalWidget() == dlg);
                kept = dlg->buttons().value(0).label == QLatin1String("mine");
                QVERIFY(read(conf).contains("label=other"));
                dlg->reject();
            });
            box->defaultButton()->click();
        });
        ok->click();
    });
    window.editButtons();
    QVERIFY(asked && kept);
    // given up: theirs comes in
    QTRY_VERIFY(window.findChild<QAction *>(QStringLiteral("button:other")));
    QVERIFY(!window.findChild<QAction *>(QStringLiteral("button:mine")));
    // and without a change there is no question
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<ButtonsDialog *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        dlg->findChild<QTableWidget *>()->item(0, 0)->setText(QStringLiteral("mine"));
        dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QVERIFY(!qobject_cast<QMessageBox *>(QApplication::activeModalWidget()));
    });
    window.editButtons();
    QVERIFY(window.findChild<QAction *>(QStringLiteral("button:mine")));
    QSignalSpy finished(&engine, &Engine::finished);
    engine.quit();
    QTRY_COMPARE(finished.count(), 1);
    for (const char *group : {"buttons", "macros", "highlights", "worlds", "worldOptions", "text", "window", "sound"})
        AppSettings().remove(QLatin1String(group));
}

// Help › Check for New Release, against a web server of ours; then the
// packages downloaded, checked and given to what installs them.
void TestGui::newRelease()
{
    AppSettings().remove(QStringLiteral("updates"));
    const QString was = QApplication::applicationVersion();
    QApplication::setApplicationVersion(QStringLiteral("0.5.6"));
    const QByteArray contents = "a package";
    const QByteArray sum = QCryptographicHash::hash(contents, QCryptographicHash::Sha256).toHex();
    QByteArray json = "[{\"tag_name\":\"v0.9.0-beta\",\"body\":\"Hi\\n\\n**New in 0.9.0:**\\n\\n- Flying <b>cats</b>.\\n\\n"
                      "**New in 0.5.6:**\\n\\n- Old things.\\n\",\"assets\":[";
    for (const char *name : {"qtfugue-0.9.0-beta-tumbleweed.rpm", "qtfugue-common-0.9.0-beta-tumbleweed.rpm",
                             "QtFugue-0.9.0-beta-macos-apple-silicon.dmg", "QtFugue-0.9.0-beta-macos-intel.dmg"})
        json += QByteArray("{\"name\":\"") + name + "\",\"size\":"
                + QByteArray::number(contents.size()) + ",\"state\":\"uploaded\",\"digest\":\"sha256:" + sum + "\"},";
    json.chop(1);
    json += "]}]";
    QByteArray served = contents;
    QStringList asked;
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    connect(&server, &QTcpServer::newConnection, &server, [&] {
        QTcpSocket *s = server.nextPendingConnection();
        connect(s, &QTcpSocket::readyRead, s, [&, s] {
            const QByteArray path = s->readAll().split(' ').value(1);
            asked << QString::fromLatin1(path);
            const QByteArray body = path == "/releases" ? json : served;
            s->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size())
                     + "\r\n\r\n" + body);
            s->disconnectFromHost();
        });
    });
    Updates::setSource(QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort())));
    {
        Engine engine;	// not started: only the window is tested
        MainWindow window(&engine);
        window.show();
        auto *check = window.findChild<QAction *>(QStringLiteral("checkForUpdates"));
        QVERIFY(check && window.findChild<QAction *>(QStringLiteral("checkDaily"))->isChecked());
        check->trigger();
        QPointer<UpdateDialog> dlg = window.findChild<UpdateDialog *>();
        QVERIFY(dlg && dlg->isVisible());
#ifdef Q_OS_MACOS
        const bool installs = true;
#else
        const bool installs = false;	// the test isn't installed: only the page
#endif
        QCOMPARE(dlg->findChild<QPushButton *>(QStringLiteral("install"))->isVisible(), installs);
        QVERIFY(dlg->findChild<QPushButton *>(QStringLiteral("later"))->isDefault());
        const QString text = dlg->findChild<QTextBrowser *>(QStringLiteral("whatsNew"))->toPlainText();
        QVERIFY2(text.contains(QLatin1String("Flying")) && !text.contains(QLatin1String("Old things")), qPrintable(text));
        dlg->findChild<QPushButton *>(QStringLiteral("skip"))->click();
        QCOMPARE(AppSettings().value(QStringLiteral("updates/skip")).toString(), QStringLiteral("0.9.0-beta"));
        QTRY_VERIFY(!dlg);
        check->trigger();	// asked for: shown all the same
        QVERIFY(window.findChild<UpdateDialog *>());
    }
#ifdef Q_OS_UNIX
    // installing, with a script in place of pkexec
    QTemporaryDir dir;
    auto script = [&](const QByteArray &text) {
        QFile f(dir.filePath(QStringLiteral("admin")));
        if (!f.open(QIODevice::WriteOnly) || f.write("#!/bin/sh\n" + text) < 0)
            return false;
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return true;
    };
    UpdateDialog::setAdministrator(dir.filePath(QStringLiteral("admin")));
    Updates::Platform suse;
    suse.kind = Updates::Platform::Zypper;
    suse.build = QStringLiteral("tumbleweed");
    const Updates::Release release = Updates::parse(json).value(0);
    QVERIFY(script("echo \"$@\" > '" + QFile::encodeName(dir.filePath(QStringLiteral("args"))) + "'\n"
                   "for f; do :; done; cat \"$f\" > '" + QFile::encodeName(dir.filePath(QStringLiteral("last"))) + "'\n"));
    UpdateDialog dlg(release, suse, QVersionNumber(0, 5, 6));
    dlg.show();
    auto *install = dlg.findChild<QPushButton *>(QStringLiteral("install"));
    auto *status = dlg.findChild<QLabel *>(QStringLiteral("status"));
    const QString shot = qEnvironmentVariable("QTFUGUE_SCREENSHOT");
    if (!shot.isEmpty())
        QVERIFY(dlg.grab().save(QString(shot).replace(QLatin1String(".png"), QLatin1String("-release.png"))));
    served = "something else";	// not what the checksum is of: never installed
    install->click();
    QTRY_VERIFY2(status->text().contains(QLatin1String("checksum")), qPrintable(status->text()));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("args"))));
    QVERIFY(install->isEnabled());
    served = contents;
    asked.clear();
    install->click();
    QTRY_VERIFY2(status->text().contains(QLatin1String("is installed")), qPrintable(status->text()));
    QCOMPARE(asked, (QStringList{QStringLiteral("/v0.9.0-beta/qtfugue-0.9.0-beta-tumbleweed.rpm"),
                                 QStringLiteral("/v0.9.0-beta/qtfugue-common-0.9.0-beta-tumbleweed.rpm")}));
    QFile args(dir.filePath(QStringLiteral("args"))), last(dir.filePath(QStringLiteral("last")));
    QVERIFY(args.open(QIODevice::ReadOnly) && last.open(QIODevice::ReadOnly));
    const QByteArray given = args.readAll();
    QVERIFY2(given.startsWith("zypper --non-interactive install --allow-unsigned-rpm /"), given.constData());
    QCOMPARE(last.readAll(), contents);
    // it fails, or no password is given: says so, with the command to use
    for (const auto &[code, why] : {std::pair<const char *, const char *>{"echo no space; exit 4\n", "no space"},
                                    {"exit 126\n", "password wasn't given"}}) {
        QVERIFY(script(code));
        UpdateDialog again(release, suse, QVersionNumber(0, 5, 6));
        again.show();
        again.findChild<QPushButton *>(QStringLiteral("install"))->click();
        auto *said = again.findChild<QLabel *>(QStringLiteral("status"));
        QTRY_VERIFY2(said->text().contains(QLatin1String(why)), qPrintable(said->text()));
        QVERIFY(said->text().contains(QLatin1String("sudo zypper")));
    }
    UpdateDialog::setAdministrator(QString());
#endif
    Updates::setSource(QUrl());
    QApplication::setApplicationVersion(was);
    AppSettings().remove(QStringLiteral("updates"));
}

// Help › Report a Bug and Request a Feature open GitHub's page.
class Opened : public QObject {
    Q_OBJECT
public slots:
    void open(const QUrl &url) { urls << url; }

public:
    QList<QUrl> urls;
};

void TestGui::reportIssue()
{
    Opened opened;
    QDesktopServices::setUrlHandler(QStringLiteral("https"), &opened, "open");
    Engine engine;
    MainWindow window(&engine);
    window.findChild<QAction *>(QStringLiteral("reportBug"))->trigger();
    window.findChild<QAction *>(QStringLiteral("requestFeature"))->trigger();
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
    QCOMPARE(opened.urls.size(), 2);
    for (const QUrl &u : std::as_const(opened.urls))
        QCOMPARE(u.path(), QStringLiteral("/aaronw2/qtfugue/issues/new"));
}

void TestGui::tfrcEditor()
{
    TfHelp help;
    QVERIFY(help.load(QStringLiteral(TF_LIB_DIR "/tf-help")));
    QString title;
    QVERIFY(help.html(QStringLiteral("def"), &title).contains(QLatin1String("Define a")));
    QCOMPARE(title, QStringLiteral("/def"));
    QVERIFY(!help.html(QStringLiteral("hiliteattr"), &title).isEmpty());	// a variable: a part
    QVERIFY2(title.endsWith(QLatin1String("hiliteattr")), qPrintable(title));
    QVERIFY(help.html(QStringLiteral("tfrc")).contains(QLatin1String("href=\"topic:")));	// links
    QVERIFY(help.html(QStringLiteral("no-such-topic")).isEmpty());

    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral(".tfrc"));
    const QString mine = dir.filePath(QStringLiteral("config/tfrc"));
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("/addworld taps example.org 2069\n");
    }
    Engine engine;	// not started: the file is what's tested
    MainWindow window(&engine);
    window.setTfrcPath(path, mine);
    window.setLibDir(QStringLiteral(TF_LIB_DIR));
    window.show();

    QString first, onWord, linked;
    QTimer::singleShot(0, this, [&] {
        auto *dlg = qobject_cast<TfrcEditor *>(QApplication::activeModalWidget());
        QVERIFY(dlg);
        first = dlg->topic();
        auto *text = dlg->findChild<QPlainTextEdit *>(QStringLiteral("tfrcText"));
        QCOMPARE(text->toPlainText(), QStringLiteral("/addworld taps example.org 2069\n"));
        QTextCursor c = text->textCursor();
        c.setPosition(3);	// in "/addworld"
        text->setTextCursor(c);
        dlg->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(dlg));
        QTest::keyClick(text, Qt::Key_F1);
        onWord = dlg->topic();
        auto *browser = dlg->findChild<QTextBrowser *>(QStringLiteral("helpText"));
        emit browser->anchorClicked(QUrl(QStringLiteral("topic:/connect")));
        linked = dlg->topic();
        c.movePosition(QTextCursor::End);
        text->setTextCursor(c);
        text->insertPlainText(QStringLiteral("/load watchfor.tf\n"));
        dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    });
    {	// two had read ~/.tfrc, and the other was first to make QtFugue's own
        TfrcFile a, b;
        QString error;
        const QString both = dir.filePath(QStringLiteral("both"));
        for (TfrcFile *t : {&a, &b}) {
            QVERIFY(t->load(path));
            t->setSaveTo(both);
        }
        QVERIFY(a.saveText(QStringLiteral("/echo a\n"), &error));
        QVERIFY(!b.saveText(QStringLiteral("/echo b\n"), &error));
        QVERIFY2(error.contains(QLatin1String("was made by something else")), qPrintable(error));
        QVERIFY(a.saveText(QStringLiteral("/echo again\n"), &error));	// it is its own now
    }
    window.findChild<QAction *>(QStringLiteral("editTfrc"))->trigger();
    QCOMPARE(first, QStringLiteral("tfrc"));
    QCOMPARE(onWord, QStringLiteral("/addworld"));
    QCOMPARE(linked, QStringLiteral("/connect"));
    QFile saved(mine);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), QByteArray("/addworld taps example.org 2069\n/load watchfor.tf\n"));
    QFile original(path);
    QVERIFY(original.open(QIODevice::ReadOnly));
    QCOMPARE(original.readAll(), QByteArray("/addworld taps example.org 2069\n"));	// for terminal tf
}

#include "test_gui.moc"
