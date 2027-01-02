// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"

#include "buttonsdialog.h"
#include "helpwindow.h"
#include "highlightdialog.h"
#include "inputformatsdialog.h"
#include "soundplayer.h"
#include "spelling.h"
#include "tfrceditor.h"
#include "updatedialog.h"
#include "watchfordialog.h"
#include "worldsdialog.h"
#include "addworlddialog.h"
#include "macrosdialog.h"
#include "core/dictionarydownload.h"
#include "core/issues.h"
#include "core/passwordstore.h"
#include "core/paths.h"
#include "core/spellchecker.h"
#include "core/tfrc.h"
#include "core/updates.h"
#include "worldtab.h"

#include <QUrl>
#include <QDesktopServices>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileSystemWatcher>
#include <QFontDialog>
#include <QInputDialog>
#include <QKeySequence>
#include <QLocale>
#include <QMenuBar>
#include <QLabel>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>

#include <algorithm>
#include <utility>

#ifdef Q_OS_MACOS
static constexpr bool HasDock = true;
#else
static constexpr bool HasDock = false;
#endif

static QString key(const QString &world)
{
    return world.toLower();	// tf compares world names without case
}

MainWindow::MainWindow(Engine *engine, QWidget *parent)
    : QMainWindow(parent), m_engine(engine)
{
    setWindowTitle(tr("QtFugue"));
    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
    m_tabs->setMovable(true);
    m_tabs->setTabsClosable(true);
    // tf's status line under the tabs, as under tf's output in a terminal
    m_statusArea = new QWidget;
    m_statusArea->setObjectName(QStringLiteral("statusLine"));
    m_statusArea->setAccessibleName(tr("Status line"));	// the rows read as their text
    m_statusArea->setAutoFillBackground(true);
    m_statusArea->setVisible(false);
    auto *statusLayout = new QVBoxLayout(m_statusArea);
    statusLayout->setContentsMargins(0, 0, 0, 0);
    statusLayout->setSpacing(0);
    auto *central = new QWidget;
    auto *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    centralLayout->addWidget(m_tabs, 1);
    centralLayout->addWidget(m_statusArea);
    setCentralWidget(central);
    connect(m_engine, &Engine::statusChanged, this, &MainWindow::setStatusLine);

    {
        AppSettings s;
        const Theme theme = Theme::find(s.value(QStringLiteral("window/theme")).toString());
        m_style.setTheme(theme);
        theme.applyToApplication();
        m_formats = InputFormats::load(s);
        m_rules = Highlights::load(s);
        m_watchfor = Watchfor::load(s);
        m_buttons = CommandButtons::load(s);
        m_spellAsYouType = s.value(QStringLiteral("spelling/asYouType"), true).toBool();
        m_ownWorlds = Worlds::load(s);
        m_macros = CommandMacros::load(s);
        // off by default: Fuzzball MUCK drops bytes of UTF-8 characters
        m_engine->setUtf8(s.value(QStringLiteral("text/utf8"), false).toBool());
    }
    startWorlds();
    applyStatusStyle();
    m_sound = new SoundPlayer(this);
    m_spell = new SpellChecker(this);
    m_language = AppSettings().value(QStringLiteral("spelling/language")).toString();
    if (SpellChecker::builtIn())
        m_spell->load(m_language);

    m_console = new WorldTab(QString(), &m_style, &m_formats, m_tabs);
    if (SpellChecker::builtIn())
        m_console->setSpelling(m_spell, m_spellAsYouType);
    connect(m_console, &WorldTab::lineEntered, m_engine, &Engine::sendLine);
    connect(m_console, &WorldTab::highlightRequested, this, &MainWindow::highlightText);
    m_tabs->addTab(m_console, tr("tf"));
    m_tabs->setTabToolTip(0, tr("TinyFugue's own messages and commands"));
    // tf's own tab can't be closed
    m_tabs->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    m_tabs->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);

    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        showForWorld();	// its buttons and macros
        updateMacroActions();	// checked: the macro running in this tab's world
        if (WorldTab *tab = currentTab()) {
            m_engine->setForeground(tab->world());	// the status line's world
            m_unseen.remove(tab);
            updateTabTitle(tab);
            tab->focusInput();
        }
    });

    connect(m_engine, &Engine::lineReceived, this, &MainWindow::onLine);
    connect(m_engine, &Engine::promptChanged, this, &MainWindow::onPrompt);
    connect(m_engine, &Engine::worldEvent, this, &MainWindow::onWorldEvent);
    connect(m_engine, &Engine::bell, this, [] { QApplication::beep(); });
    connect(m_engine, &Engine::playSound, this, [this](const QString &name, int percent) {
        soundProblem(name, m_sound->play(name, percent));
    });
    connect(m_engine, &Engine::stopSounds, m_sound, &SoundPlayer::stop);
    connect(m_engine, &Engine::shellRunning, this, [this](bool running) {
        m_shellRunning = running;
        updateMacroActions();
    });
    connect(m_engine, &Engine::finished, this, &MainWindow::onEngineFinished);

    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(200);
    connect(m_resizeTimer, &QTimer::timeout, this, &MainWindow::sendScreenSize);

    m_buttonBar = new QToolBar(tr("Command Buttons"), this);
    m_buttonBar->setObjectName(QStringLiteral("commandButtons"));
    addToolBar(Qt::BottomToolBarArea, m_buttonBar);
    rebuildMacros();

    createMenus();
    resize(1000, 700);
    restoreSession();
    // tf reads these once it has loaded its config, so they come after the
    // .tfrc's own triggers
    applyHighlights();
    applyWatchfor();
    m_console->focusInput();
}

void MainWindow::createMenus()
{
    QMenu *world = menuBar()->addMenu(tr("&World"));
    m_connectMenu = world->addMenu(tr("&Connect"));
    rebuildConnectMenu();
    QAction *openAddr = world->addAction(tr("Connect to &Address..."));
    connect(openAddr, &QAction::triggered, this, [this] {
        bool ok = false;
        const QString addr = QInputDialog::getText(
            this, tr("Connect to Address"), tr("Host and port (for example, example.org 4201):"),
            QLineEdit::Normal, QString(), &ok);
        if (ok && !addr.trimmed().isEmpty())
            runCommand(QStringLiteral("/connect ") + addr.trimmed());
    });
    QAction *dc = world->addAction(tr("&Disconnect"));
    connect(dc, &QAction::triggered, this, [this] {
        WorldTab *tab = currentTab();
        if (tab && !tab->world().isEmpty())
            runCommand(QStringLiteral("/dc ") + tab->world());
    });
    world->addSeparator();
    QAction *add = world->addAction(tr("&Add World..."));
    add->setObjectName(QStringLiteral("addWorld"));
    connect(add, &QAction::triggered, this, &MainWindow::addWorld);
    m_deleteWorldMenu = world->addMenu(tr("D&elete World"));
    m_deleteWorldMenu->setObjectName(QStringLiteral("deleteWorldMenu"));
    // an empty menu wouldn't open on every system: it has its "none" item
    rebuildDeleteWorldMenu();
    connect(m_deleteWorldMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildDeleteWorldMenu);
    world->addSeparator();
    QAction *load = world->addAction(tr("&Load tf File..."));
    connect(load, &QAction::triggered, this, [this] {
        const QString file = QFileDialog::getOpenFileName(this, tr("Load tf File"), QString(),
                                                          tr("tf files (*.tf *tfrc);;All files (*)"));
        if (!file.isEmpty())
            runCommand(QStringLiteral("/load ") + file);
    });
    world->addSeparator();
    QAction *quit = world->addAction(tr("&Quit"));
    quit->setShortcut(QKeySequence::Quit);
    quit->setMenuRole(QAction::QuitRole);
    connect(quit, &QAction::triggered, this, &QWidget::close);

    QMenu *edit = menuBar()->addMenu(tr("&Edit"));
    QAction *copy = edit->addAction(tr("&Copy"));
    copy->setShortcut(QKeySequence::Copy);
    connect(copy, &QAction::triggered, this, [this] {
        if (WorldTab *tab = currentTab())
            tab->output()->copy();
    });
    QAction *find = edit->addAction(tr("&Find..."));
    find->setShortcut(QKeySequence::Find);
    connect(find, &QAction::triggered, this, [this] {
        if (WorldTab *tab = currentTab())
            tab->openSearch();
    });
    edit->addSeparator();
    QAction *clear = edit->addAction(tr("C&lear Output..."));
    connect(clear, &QAction::triggered, this, [this] {
        WorldTab *tab = currentTab();
        if (!tab)
            return;
        if (tab == m_console) {
            tab->clearOutput();
            return;
        }
        const auto answer = QMessageBox::question(
            this, tr("Clear Output"),
            tr("Clear %1's output? Its saved history is deleted too.").arg(tab->world()),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer == QMessageBox::Yes)
            tab->clearHistory();
    });

    QMenu *view = menuBar()->addMenu(tr("&View"));
    QAction *font = view->addAction(tr("&Font..."));
    connect(font, &QAction::triggered, this, [this] {
        bool ok = false;
        const QFont f = QFontDialog::getFont(&ok, m_style.font(), this, tr("Output Font"),
                                             QFontDialog::MonospacedFonts);
        if (!ok)
            return;
        m_style.setFont(f);
        m_console->applyStyle();
        for (WorldTab *tab : std::as_const(m_worldTabs))
            tab->applyStyle();
        applyStatusStyle();
        sendScreenSize();
    });
    m_themeMenu = view->addMenu(tr("&Theme"));
    m_themeMenu->setObjectName(QStringLiteral("themeMenu"));
    // theme files added or changed while QtFugue runs show up too
    connect(m_themeMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildThemeMenu);
    rebuildThemeMenu();
    QAction *next = view->addAction(tr("&Next Tab"));
#ifdef Q_OS_MACOS	// Command+Tab, which Qt would also give, is the system's
    next->setShortcuts({QKeySequence(Qt::META | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::Key_BraceRight)});
#else
    next->setShortcut(QKeySequence::NextChild);
#endif
    connect(next, &QAction::triggered, this,
            [this] { m_tabs->setCurrentIndex((m_tabs->currentIndex() + 1) % m_tabs->count()); });
    QAction *prev = view->addAction(tr("&Previous Tab"));
#ifdef Q_OS_MACOS
    prev->setShortcuts({QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Tab),
                        QKeySequence(Qt::CTRL | Qt::Key_BraceLeft)});
#else
    prev->setShortcut(QKeySequence::PreviousChild);
#endif
    connect(prev, &QAction::triggered, this, [this] {
        m_tabs->setCurrentIndex((m_tabs->currentIndex() + m_tabs->count() - 1) % m_tabs->count());
    });

    view->addSeparator();
    view->addAction(m_buttonBar->toggleViewAction());

    m_macroMenu = menuBar()->addMenu(tr("&Macros"));
    m_macroMenu->setObjectName(QStringLiteral("macroMenu"));
    m_stopMacroAction = new QAction(tr("&Stop Macro"), this);
    m_stopMacroAction->setObjectName(QStringLiteral("stopMacro"));
    m_stopMacroAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Period));
    connect(m_stopMacroAction, &QAction::triggered, this, &MainWindow::stopMacro);
    addAction(m_stopMacroAction);	// its shortcut works with the menu closed
    rebuildMacroMenu();

    QMenu *options = menuBar()->addMenu(tr("&Options"));
    QAction *worlds = options->addAction(tr("&Worlds..."));
    worlds->setObjectName(QStringLiteral("editWorlds"));
    connect(worlds, &QAction::triggered, this, &MainWindow::editWorlds);
    QAction *hl = options->addAction(tr("&Highlights..."));
    connect(hl, &QAction::triggered, this, &MainWindow::editHighlights);
    QAction *wf = options->addAction(tr("Watch&for Names..."));
    wf->setObjectName(QStringLiteral("editWatchfor"));
    connect(wf, &QAction::triggered, this, &MainWindow::editWatchfor);
    QAction *rc = options->addAction(tr("&Edit tfrc..."));
    rc->setObjectName(QStringLiteral("editTfrc"));
    connect(rc, &QAction::triggered, this, &MainWindow::editTfrc);
    QAction *fmt = options->addAction(tr("&Input Formats..."));
    connect(fmt, &QAction::triggered, this, &MainWindow::editInputFormats);
    QAction *btn = options->addAction(tr("Command &Buttons..."));
    connect(btn, &QAction::triggered, this, &MainWindow::editButtons);
    QAction *mac = options->addAction(tr("&Macros..."));
    mac->setObjectName(QStringLiteral("editMacros"));
    connect(mac, &QAction::triggered, this, &MainWindow::editMacros);
    options->addSeparator();
    QAction *utf8 = options->addAction(tr("Send Text as &UTF-8"));
    utf8->setObjectName(QStringLiteral("sendUtf8"));
    utf8->setCheckable(true);
    utf8->setChecked(m_engine->utf8());
    connect(utf8, &QAction::toggled, this, [this](bool on) {
        m_engine->setUtf8(on);
        saveSetting(QStringLiteral("text/utf8"), on);
    });
    QAction *hover = options->addAction(tr("Show Hover Te&xt"));
    hover->setObjectName(QStringLiteral("showHoverText"));
    hover->setCheckable(true);
    hover->setChecked(AppSettings().value(QStringLiteral("window/hoverText"), true).toBool());
    setHoverText(hover->isChecked());
    connect(hover, &QAction::toggled, this, [this](bool on) {
        setHoverText(on);
        saveSetting(QStringLiteral("window/hoverText"), on);
    });
    // sounds, when QtFugue was built with Qt Multimedia
    if (SoundPlayer::builtIn())
        createSoundMenu(options);
    if (HasDock)
        createDockMenu(options);
    // spelling, when QtFugue was built with Hunspell
    if (SpellChecker::builtIn()) {
        options->addSeparator();
        m_spellAsYouTypeAction = options->addAction(tr("Check Spelling as You &Type"));
        m_spellAsYouTypeAction->setObjectName(QStringLiteral("spellAsYouType"));
        m_spellAsYouTypeAction->setCheckable(true);
        m_spellAsYouTypeAction->setChecked(m_spellAsYouType);
        connect(m_spellAsYouTypeAction, &QAction::toggled, this, &MainWindow::setSpellCheckAsYouType);
        QAction *check = options->addAction(tr("Check &Spelling..."));
        check->setObjectName(QStringLiteral("checkSpelling"));
#ifdef Q_OS_MACOS
        check->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Colon), QKeySequence(Qt::Key_F7)});
#else
        check->setShortcut(QKeySequence(Qt::Key_F7));
#endif
        connect(check, &QAction::triggered, this, &MainWindow::checkSpelling);
        m_dictionaryMenu = options->addMenu(tr("&Dictionary"));
        m_dictionaryMenu->setObjectName(QStringLiteral("dictionaryMenu"));
        // dictionaries installed while QtFugue runs show up too
        connect(m_dictionaryMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildDictionaryMenu);
        rebuildDictionaryMenu();
    }

    QMenu *help = menuBar()->addMenu(tr("&Help"));
    QAction *guide = help->addAction(tr("&QtFugue Help"));
    guide->setObjectName(QStringLiteral("qtfugueHelp"));
#ifdef Q_OS_MACOS
    guide->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Question), QKeySequence(Qt::Key_F1)});
#else
    guide->setShortcut(QKeySequence(Qt::Key_F1));
#endif
    connect(guide, &QAction::triggered, this, [this] { showHelp(QStringLiteral("help.md")); });
    QAction *scripting = help->addAction(tr("&Scripting Guide"));
    scripting->setObjectName(QStringLiteral("scriptingGuide"));
    connect(scripting, &QAction::triggered, this, [this] { showHelp(QStringLiteral("scripting.md")); });
    QAction *tfhelp = help->addAction(tr("tf &Help"));
    connect(tfhelp, &QAction::triggered, this, [this] {
        m_tabs->setCurrentWidget(m_console);
        runCommand(QStringLiteral("/help"));
    });
    help->addSeparator();
    auto report = [this, help](const QString &text, const char *name, Issues::Kind kind) {
        QAction *a = help->addAction(text);
        a->setObjectName(QLatin1String(name));
        connect(a, &QAction::triggered, this, [this, kind] {
            const QUrl url = Issues::newIssue(kind);
            if (!QDesktopServices::openUrl(url))
                QMessageBox::warning(this, tr("Open Link"),
                                     tr("Couldn't open %1 in a web browser.")
                                         .arg(url.toString(QUrl::RemoveQuery)));
        });
    };
    report(tr("Report a &Bug..."), "reportBug", Issues::Bug);
    report(tr("Request a &Feature..."), "requestFeature", Issues::Feature);
    help->addSeparator();
    QAction *updates = help->addAction(tr("Check for &New Release..."));
    updates->setObjectName(QStringLiteral("checkForUpdates"));
    connect(updates, &QAction::triggered, this, &MainWindow::checkForUpdates);
    QAction *daily = help->addAction(tr("Check Every &Day"));
    daily->setObjectName(QStringLiteral("checkDaily"));
    daily->setCheckable(true);
    daily->setChecked(AppSettings().value(QStringLiteral("updates/daily"), true).toBool());
    connect(daily, &QAction::toggled, this, [this](bool on) {
        saveSetting(QStringLiteral("updates/daily"), on);
    });
    help->addSeparator();
    QAction *about = help->addAction(tr("&About QtFugue"));
    about->setMenuRole(QAction::AboutRole);
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(
            this, tr("About QtFugue"),
            tr("<p><b>QtFugue %1</b></p>"
               "<p>TinyFugue's engine with a Qt interface, based on "
               "<a href=\"https://tinyfugue.sourceforge.net/\">TinyFugue</a> 5.0 beta 8.</p>"
               "<p>TinyFugue is copyright 1993-2007 Ken Keys.<br>"
               "QtFugue is copyright 2026 Aaron Williams.</p>"
               "<p>QtFugue is free software under the GNU General Public License, "
               "version 3 or later.</p>")
                .arg(QApplication::applicationVersion()));
    });
}

// ---- new releases ----

void MainWindow::startUpdateChecks()
{
    // not while the window is still opening and logging in
    QTimer::singleShot(10000, this, &MainWindow::checkInBackground);
    auto *timer = new QTimer(this);	// QtFugue may run for days
    connect(timer, &QTimer::timeout, this, &MainWindow::checkInBackground);
    timer->start(3600000);
}

void MainWindow::checkInBackground()
{
    AppSettings s;
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDateTime last = s.value(QStringLiteral("updates/checked")).toDateTime();
    if (!s.value(QStringLiteral("updates/daily"), true).toBool() || m_update || m_closing
        || (last.isValid() && last <= now && last.secsTo(now) < 23 * 3600))
        return;
    auto *check = new UpdateCheck(this);
    connect(check, &UpdateCheck::finished, this, [this, check] {
        check->deleteLater();
        if (check->errorString().isEmpty())	// else quietly: it tries again in an hour
            offerUpdate(*check, false);
    });
    check->start();
}

void MainWindow::checkForUpdates()
{
    if (m_update) {
        m_update->raise();
        m_update->activateWindow();
        return;
    }
    UpdateCheck check;
    {
        QProgressDialog progress(tr("Looking for a newer release..."), tr("Cancel"), 0, 0, this);
        progress.setWindowTitle(tr("New Release"));
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(400);
        QEventLoop loop;
        connect(&check, &UpdateCheck::finished, &loop, &QEventLoop::quit);
        connect(&progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
        check.start();
        progress.setValue(0);
        loop.exec();
        if (progress.wasCanceled())
            return;
    }
    if (!check.errorString().isEmpty())
        QMessageBox::warning(this, tr("New Release"),
                             tr("Couldn't look for a newer release.\n\n%1").arg(check.errorString()));
    else if (!offerUpdate(check, true))
        QMessageBox::information(this, tr("New Release"),
                                 tr("You have the newest release, QtFugue %1.")
                                     .arg(QApplication::applicationVersion()));
}

bool MainWindow::offerUpdate(const UpdateCheck &check, bool asked)
{
    AppSettings s;
    s.setValue(QStringLiteral("updates/checked"), QDateTime::currentDateTimeUtc());
    const QVersionNumber current = QVersionNumber::fromString(QApplication::applicationVersion());
    const Updates::Platform platform = Updates::platform();
    const Updates::Release release = Updates::newest(check.releases(), current, platform);
    if (release.version.isNull())
        return false;
    const QString skip = QStringLiteral("updates/skip");
    if (m_update || (!asked && s.value(skip).toString() == release.name))
        return true;
    m_update = new UpdateDialog(release, platform, current, this);
    m_update->setAttribute(Qt::WA_DeleteOnClose);
    if (!asked)	// typing goes on in the window
        m_update->setAttribute(Qt::WA_ShowWithoutActivating);
    connect(m_update, &UpdateDialog::skipped, this,
            [skip, name = release.name] { AppSettings().setValue(skip, name); });
    connect(m_update, &UpdateDialog::setupReady, this, [this](const QString &setup) {
        m_setup = setup;
        close();	// closeEvent() starts it, unless the user stays
    });
    m_update->show();
    return true;
}

// ---- themes ----

void MainWindow::rebuildThemeMenu()
{
    m_themeMenu->clear();
    // clear() takes the actions, not the group that held them
    qDeleteAll(m_themeMenu->findChildren<QActionGroup *>(Qt::FindDirectChildrenOnly));
    auto *group = new QActionGroup(m_themeMenu);
    group->setExclusive(true);
    const auto themes = Theme::all();
    for (const Theme &t : themes) {
        QAction *a = m_themeMenu->addAction(QString(t.name).replace(QLatin1Char('&'), QLatin1String("&&")));
        a->setData(t.id);
        a->setCheckable(true);
        a->setChecked(t.id == m_style.theme());
        group->addAction(a);
        const QString id = t.id;
        connect(a, &QAction::triggered, this, [this, id] { chooseTheme(id); });
    }
}

void MainWindow::chooseTheme(const QString &id)
{
    const Theme theme = Theme::find(id);	// read again: its file may have changed
    showTheme(theme);
    AppSettings().setValue(QStringLiteral("window/theme"), theme.id);
}

void MainWindow::showTheme(const Theme &theme)
{
    m_style.setTheme(theme);
    theme.applyToApplication();
    m_console->applyTheme();
    for (WorldTab *tab : std::as_const(m_worldTabs)) {
        tab->applyTheme();
        updateTabTitle(tab);
    }
    applyStatusStyle();
}

// ---- help ----

void MainWindow::showHelp(const QString &page)
{
    if (!m_help)
        m_help = new HelpWindow(this);
    // already on that page: leave it where it was being read
    if (m_help->page() != page)
        m_help->showPage(page);
    m_help->show();	// beside the main window, which stays usable
    m_help->raise();
    m_help->activateWindow();
}

// ---- hover text ----

// Off: the whole program's tool tips, dialogs' too, are dropped before any
// widget shows them.
void MainWindow::setHoverText(bool on)
{
    qApp->removeEventFilter(this);
    if (!on) {
        qApp->installEventFilter(this);
        QToolTip::hideText();
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // only installed while hover text is off
    if (event->type() == QEvent::ToolTip)
        return true;
    return QMainWindow::eventFilter(watched, event);
}

// ---- spelling ----

void MainWindow::setSpellCheckAsYouType(bool on)
{
    m_spellAsYouType = on;
    saveSetting(QStringLiteral("spelling/asYouType"), on);
    m_console->setSpellCheckAsYouType(on);
    for (WorldTab *tab : std::as_const(m_worldTabs))
        tab->setSpellCheckAsYouType(on);
}

void MainWindow::checkSpelling()
{
    WorldTab *tab = currentTab();
    if (!tab)
        return;
    if (!m_spell->isReady() && DictionaryDownload::offered()) {
        QMessageBox::warning(this, tr("Check Spelling"),
                             tr("There is no spelling dictionary. To get one, choose "
                                "Options › Dictionary › Download Dictionary."));
        return;
    }
    if (!m_spell->isReady()) {
        QMessageBox::warning(this, tr("Check Spelling"),
                             tr("There is no spelling dictionary. Install a Hunspell dictionary "
                                "from your system's packages, or put one (a .dic and an .aff "
                                "file) in %1.")
                                 .arg(QDir::toNativeSeparators(
                                     QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                     + QStringLiteral("/dictionaries"))));
        return;
    }
    SpellCheckDialog dlg(tab->input(), m_spell, this);
    dlg.exec();
    tab->focusInput();
}

// A dictionary's name as people read it: "English (United States)", and its
// code, en_US, in case two read alike.
static QString dictionaryName(const QString &language)
{
    const QLocale loc(language);
    if (loc.language() == QLocale::C)
        return language;
    QString name = QLocale::languageToString(loc.language());
    if (language.contains(QLatin1Char('_')) && loc.territory() != QLocale::AnyTerritory)
        name = MainWindow::tr("%1 (%2)").arg(name, QLocale::territoryToString(loc.territory()));
    return MainWindow::tr("%1 - %2").arg(name, language);
}

void MainWindow::rebuildDictionaryMenu()
{
    m_dictionaryMenu->clear();
    // clear() takes the actions, not the group that held them
    qDeleteAll(m_dictionaryMenu->findChildren<QActionGroup *>(Qt::FindDirectChildrenOnly));
    const QStringList languages = SpellChecker::availableLanguages();
    if (languages.isEmpty()) {
        QAction *none = m_dictionaryMenu->addAction(
            DictionaryDownload::offered() ? tr("No dictionaries found")
                                          : tr("No dictionaries found (install a Hunspell dictionary)"));
        none->setEnabled(false);
    }
    auto *group = new QActionGroup(m_dictionaryMenu);
    group->setExclusive(true);
    for (const QString &l : languages) {
        QAction *a = m_dictionaryMenu->addAction(dictionaryName(l));
        a->setData(l);
        a->setCheckable(true);
        a->setChecked(m_spell->isReady() && l == m_spell->language());
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, l] { chooseDictionary(l); });
    }
    if (DictionaryDownload::offered()) {
        m_dictionaryMenu->addSeparator();
        QAction *download = m_dictionaryMenu->addAction(tr("&Download Dictionary..."));
        download->setObjectName(QStringLiteral("downloadDictionary"));
        connect(download, &QAction::triggered, this, &MainWindow::downloadDictionary);
    }
}

void MainWindow::chooseDictionary(const QString &language)
{
    if (m_spell->isReady() && language == m_spell->language())
        return;
    const QString before = m_spell->language();
    if (!m_spell->load(language) || m_spell->language() != language) {
        QMessageBox::warning(this, tr("Dictionary"),
                             tr("Couldn't load the %1 dictionary.").arg(dictionaryName(language)));
        if (!before.isEmpty())
            m_spell->load(before);
        return;
    }
    m_language = language;
    AppSettings().setValue(QStringLiteral("spelling/language"), language);
}

void MainWindow::downloadDictionary()
{
    QStringList languages = DictionaryDownload::languages();
    std::sort(languages.begin(), languages.end(), [](const QString &a, const QString &b) {
        return dictionaryName(a).localeAwareCompare(dictionaryName(b)) < 0;
    });
    QStringList names;
    for (const QString &l : std::as_const(languages))
        names << dictionaryName(l);
    // start at the system's language: fr_CA's is fr
    const QString system = QLocale::system().name();
    qsizetype current = languages.indexOf(system);
    if (current < 0)
        current = languages.indexOf(system.section(QLatin1Char('_'), 0, 0));
    if (current < 0)
        current = languages.indexOf(QStringLiteral("en_US"));
    bool ok = false;
    const QString name = QInputDialog::getItem(this, tr("Download Dictionary"),
                                               tr("Dictionary to download from LibreOffice's collection:"),
                                               names, int(current), false, &ok);
    if (!ok)
        return;
    const QString language = languages.at(names.indexOf(name));

    DictionaryDownload download;
    {
        QProgressDialog progress(tr("Downloading the %1 dictionary...").arg(name), tr("Cancel"), 0, 0, this);
        progress.setWindowTitle(tr("Download Dictionary"));
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(400);
        QEventLoop loop;
        connect(&download, &DictionaryDownload::finished, &loop, &QEventLoop::quit);
        connect(&progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
        download.start(language);
        progress.setValue(0);
        loop.exec();
        if (progress.wasCanceled())
            return;
    }
    if (!download.errorString().isEmpty()) {
        QMessageBox::warning(this, tr("Download Dictionary"),
                             tr("Couldn't download the %1 dictionary.\n\n%2").arg(name, download.errorString()));
        return;
    }
    chooseDictionary(language);
}

void MainWindow::runCommand(const QString &command)
{
    m_engine->runCommand(command);
}

WorldTab *MainWindow::currentTab() const
{
    return qobject_cast<WorldTab *>(m_tabs->currentWidget());
}

WorldTab *MainWindow::tabFor(const QString &world, bool create)
{
    if (world.isEmpty())
        return m_console;
    if (WorldTab *tab = m_worldTabs.value(key(world)))
        return tab;
    if (!create)
        return nullptr;
    auto *tab = new WorldTab(world, &m_style, &m_formats, m_tabs);
    if (SpellChecker::builtIn())
        tab->setSpelling(m_spell, m_spellAsYouType);
    connect(tab, &WorldTab::lineEntered, m_engine, &Engine::sendLine);
    connect(tab, &WorldTab::highlightRequested, this, &MainWindow::highlightText);
    m_worldTabs.insert(key(world), tab);
    m_tabs->addTab(tab, world);
    tab->loadHistory(WorldTab::MaxLines);
    updateTabTitle(tab);
    saveSession();
    return tab;
}

void MainWindow::onLine(const QString &world, const StyledLine &line)
{
    WorldTab *tab = tabFor(world, true);
    tab->appendLine(line);
    markActivity(tab);
    if (MacroRun *run = m_runs.value(key(world)))
        run->lineArrived(TfStyle::decode(line.text));	// as the output shows it
}

void MainWindow::onPrompt(const QString &world, const StyledLine &prompt)
{
    if (WorldTab *tab = tabFor(world, !prompt.text.isEmpty()))
        tab->setPrompt(prompt);
}

void MainWindow::markActivity(WorldTab *tab)
{
    if (tab == currentTab() && isActiveWindow())
        return;
    if (tab != currentTab() && !m_unseen.contains(tab)) {
        m_unseen.insert(tab);
        updateTabTitle(tab);
    }
    if (HasDock)
        markDock(tab);
    else if (!isActiveWindow())
        QApplication::alert(this);
}

void MainWindow::markDock(WorldTab *tab)
{
    if (QGuiApplication::applicationState() == Qt::ApplicationActive
        || m_dockNotice == QLatin1String("nothing"))
        return;
    const bool first = m_dockTabs.isEmpty();	// since QtFugue was last in use
    m_dockTabs.insert(tab);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    qApp->setBadgeNumber(m_dockTabs.size());
#endif
    // without a time, a Mac's icon bounces until QtFugue is in use again
    if (m_dockNotice == QLatin1String("keepBouncing"))
        QApplication::alert(this);
    else if (m_dockNotice == QLatin1String("bounce") && first)
        QApplication::alert(this, 1000);
}

void MainWindow::updateTabTitle(WorldTab *tab)
{
    const int i = m_tabs->indexOf(tab);
    if (i < 0 || tab == m_console)
        return;
    QString title = tab->world();
    QString state;
    switch (tab->state()) {
    case WorldTab::Connecting: state = tr("connecting"); break;
    case WorldTab::Connected: state = tr("connected"); break;
    case WorldTab::NotConnected: state = tr("not connected"); break;
    }
    if (tab->state() == WorldTab::Connecting)
        title += QStringLiteral(" …");
    else if (tab->state() == WorldTab::NotConnected)
        title = QStringLiteral("(%1)").arg(title);
    if (m_unseen.contains(tab))
        title += QStringLiteral(" •");
    m_tabs->setTabText(i, title);
    m_tabs->setTabToolTip(i, m_unseen.contains(tab) ? tr("%1, %2, new text").arg(tab->world(), state)
                                                    : tr("%1, %2").arg(tab->world(), state));
    // the application's palette: a new theme reaches the window's later
    m_tabs->tabBar()->setTabTextColor(i, m_unseen.contains(tab)
                                             ? QApplication::palette().color(QPalette::Highlight)
                                             : QColor());
}

void MainWindow::onWorldEvent(const QString &world, Engine::WorldEvent event)
{
    switch (event) {
    case Engine::Defined:
        if (!m_worlds.contains(world, Qt::CaseInsensitive)) {
            m_worlds.append(world);
            rebuildConnectMenu();
        }
        // a rule for this world couldn't be defined before the world was
        for (const HighlightRule &r : std::as_const(m_rules)) {
            if (r.enabled && key(r.world) == key(world)) {
                applyHighlights();
                break;
            }
        }
        break;
    case Engine::Undefined:
        m_worlds.removeIf([&](const QString &w) { return key(w) == key(world); });
        rebuildConnectMenu();
        break;
    case Engine::Connecting:
    case Engine::Connected:
    case Engine::Disconnected: {
        WorldTab *tab = tabFor(world, event != Engine::Disconnected);
        if (!tab)
            break;
        tab->setState(event == Engine::Connecting  ? WorldTab::Connecting
                      : event == Engine::Connected ? WorldTab::Connected
                                                   : WorldTab::NotConnected);
        if (event == Engine::Connecting) {
            m_tabs->setCurrentWidget(tab);
            sendScreenSize();
        }
        if (event == Engine::Disconnected) {
            tab->setPrompt(StyledLine());
            if (MacroRun *run = m_runs.value(key(world)))
                run->disconnected();
        }
        updateTabTitle(tab);
        break;
    }
    case Engine::Foreground:
        // tf switches the foreground for every typed line; the GUI's tabs
        // already show each world, so there's nothing to change here.
        break;
    }
}

void MainWindow::rebuildConnectMenu()
{
    m_connectMenu->clear();
    if (m_worlds.isEmpty()) {
        QAction *none = m_connectMenu->addAction(tr("No worlds defined (World › Add World...)"));
        none->setEnabled(false);
        return;
    }
    for (const QString &w : std::as_const(m_worlds)) {
        if (w.compare(QLatin1String("default"), Qt::CaseInsensitive) == 0)
            continue;
        QAction *a = m_connectMenu->addAction(w);
        connect(a, &QAction::triggered, this, [this, w] {
            WorldTab *tab = tabFor(w, false);
            if (tab && tab->state() != WorldTab::NotConnected) {
                m_tabs->setCurrentWidget(tab);
                return;
            }
            runCommand(QStringLiteral("/connect ") + w);
        });
    }
}

void MainWindow::closeTab(int index)
{
    auto *tab = qobject_cast<WorldTab *>(m_tabs->widget(index));
    if (!tab || tab == m_console)
        return;
    if (tab->state() != WorldTab::NotConnected) {
        const auto answer = QMessageBox::question(
            this, tr("Close %1").arg(tab->world()),
            tr("%1 is still connected. Disconnect and close its tab?").arg(tab->world()),
            QMessageBox::Close | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Close)
            return;
        runCommand(QStringLiteral("/dc ") + tab->world());
    }
    if (MacroRun *run = m_runs.value(key(tab->world())))
        run->stop();	// nothing left to watch it in
    m_worldTabs.remove(key(tab->world()));
    m_unseen.remove(tab);
    m_tabs->removeTab(index);
    tab->deleteLater();
    saveSession();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_engineDone) {
        event->accept();
        const QString setup = std::exchange(m_setup, QString());
        if (!setup.isEmpty() && !QProcess::startDetached(setup, {}))
            QMessageBox::warning(nullptr, tr("New Release"),
                                 tr("Couldn't start %1.").arg(QDir::toNativeSeparators(setup)));
        return;
    }
    int connected = 0;
    for (WorldTab *tab : std::as_const(m_worldTabs))
        connected += tab->state() == WorldTab::Connected;
    if (connected > 0 && !m_closing) {
        const auto answer = QMessageBox::question(
            this, tr("Quit QtFugue"),
            connected == 1 ? tr("A world is still connected. Disconnect and quit?")
                           : tr("%1 worlds are still connected. Disconnect and quit?").arg(connected),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes) {
            m_setup.clear();
            event->ignore();
            return;
        }
    }
    m_closing = true;
    saveSession();
    event->ignore();	// close when the engine has finished
    m_engine->quit();
    // if tf doesn't finish (busy in a macro), close anyway
    QTimer::singleShot(3000, this, [this] {
        m_engineDone = true;
        close();
    });
}

void MainWindow::onEngineFinished()
{
    m_engineDone = true;
    if (m_closing) {
        close();
        return;
    }
    // tf quit by itself (/quit typed): close the window too
    close();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    m_resizeTimer->start();
}

void MainWindow::sendScreenSize()
{
    if (WorldTab *tab = currentTab()) {
        const QSize c = tab->cells();
        // the status row spans the window, past the output's scrollbar
        const int cw = QFontMetrics(m_style.font()).horizontalAdvance(QLatin1Char('M'));
        const int status = cw > 0 ? centralWidget()->contentsRect().width() / cw : 0;
        m_engine->setScreenSize(c.width(), c.height(), status);
    }
}

// ---- settings ----

void MainWindow::saveSession()
{
    QStringList worlds;
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *tab = qobject_cast<WorldTab *>(m_tabs->widget(i));
        if (tab && tab != m_console)
            worlds << tab->world();
    }
    AppSettings s;
    s.setValue(QStringLiteral("session/worlds"), worlds);
    const auto *cur = currentTab();
    s.setValue(QStringLiteral("session/current"), cur ? cur->world() : QString());
}

void MainWindow::restoreSession()
{
    AppSettings s;
    const QStringList worlds = s.value(QStringLiteral("session/worlds")).toStringList();
    const QString current = s.value(QStringLiteral("session/current")).toString();
    for (const QString &w : worlds)
        if (!w.isEmpty())
            tabFor(w, true);
    if (WorldTab *tab = tabFor(current, false))
        m_tabs->setCurrentWidget(tab);
}

// ---- settings another QtFugue saved ----

void MainWindow::setTfrcPath(const QString &path, const QString &saveTo)
{
    m_tfrcPath = path;
    m_tfrcSaveTo = saveTo;
    m_tfrcKnown.load(path);
}

void MainWindow::tfrcSaved()
{
    m_tfrcKnown.load(m_tfrcPath);
}

bool MainWindow::mayReplace(bool same, const QString &dialog)
{
    if (same)
        return true;
    QMessageBox box(QMessageBox::Warning, dialog,
                    tr("Another QtFugue changed these settings while this was open."),
                    QMessageBox::NoButton, QApplication::activeWindow());
    box.setInformativeText(tr("If you save yours, its changes are lost. To see them, go back, "
                              "cancel, and open %1 again.").arg(dialog));
    QAbstractButton *save = box.addButton(tr("&Save Mine"), QMessageBox::DestructiveRole);
    save->setObjectName(QStringLiteral("saveMine"));
    QPushButton *back = box.addButton(tr("&Go Back"), QMessageBox::RejectRole);
    back->setObjectName(QStringLiteral("goBack"));
    box.setDefaultButton(back);
    box.setEscapeButton(back);
    box.exec();
    return box.clickedButton() == save;
}

bool MainWindow::sameOwnWorlds(QSettings &s) const
{
    const QList<WorldDef> saved = Worlds::load(s);
    return Worlds::allOptions(s) == m_worldOptions
        && std::equal(saved.begin(), saved.end(), m_ownWorlds.begin(), m_ownWorlds.end(),
                      [](const WorldDef &a, const WorldDef &b) {
                          return a.name == b.name && a.sameForTf(b) && a.sameCredentials(b);
                      });
}

void MainWindow::saveSetting(const QString &name, const QVariant &value)
{
    if (!m_reloading)
        AppSettings().setValue(name, value);
}

void MainWindow::followSettings()
{
    m_reloadTimer = new QTimer(this);
    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(300);	// several files may be saved together
    connect(m_reloadTimer, &QTimer::timeout, this, &MainWindow::reloadSettings);
    m_watcher = new QFileSystemWatcher(this);
    auto changed = [this] { m_reloadTimer->start(); };
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, changed);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, changed);
    QDir().mkpath(Paths::configDir());
    reloadSettings();	// starts watching, and catches what changed since they were read
}

void MainWindow::reloadSettings()
{
    if (m_closing || m_engineDone)
        return;
    // A file that is replaced, as most are when saved, is no longer watched.
    // The folder tells of a new one.
    for (const QString &path : {Paths::configDir(), Paths::settingsFile(), m_tfrcPath})
        if (QFileInfo::exists(path) && !m_watcher->files().contains(path)
            && !m_watcher->directories().contains(path))
            m_watcher->addPath(path);
    // not under an open dialog or menu, which work with what there is now
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget()) {
        m_reloadTimer->start(1000);
        return;
    }
    m_reloadTimer->setInterval(300);
    m_reloading = true;	// what follows saves nothing, or two copies could answer each other
    AppSettings s;
    auto check = [this](const char *action, bool on) {
        if (auto *a = findChild<QAction *>(QLatin1String(action)))
            a->setChecked(on);	// does the rest, if it wasn't
    };
    auto choose = [this](const char *menu, const QVariant &data) {
        if (auto *m = findChild<QMenu *>(QLatin1String(menu)))
            for (QAction *a : m->actions())
                if (a->data() == data)
                    a->setChecked(true);
    };

    const Theme theme = Theme::find(s.value(QStringLiteral("window/theme")).toString());
    if (theme.id != m_style.theme()) {
        showTheme(theme);
        rebuildThemeMenu();
    }
    check("sendUtf8", s.value(QStringLiteral("text/utf8"), false).toBool());
    check("showHoverText", s.value(QStringLiteral("window/hoverText"), true).toBool());
    check("checkDaily", s.value(QStringLiteral("updates/daily"), true).toBool());
    check("spellAsYouType", s.value(QStringLiteral("spelling/asYouType"), true).toBool());
    m_sound->reload();
    check("muteSounds", m_sound->muted());
    check("soundsInBackground", m_sound->onlyInBackground());
    choose("soundVolume", m_sound->volume());
    const QString notice = s.value(QStringLiteral("window/dockNotice")).toString();
    if (HasDock && !notice.isEmpty() && notice != m_dockNotice) {
        m_dockNotice = notice;
        choose("dockMenu", notice);
    }
    const QString language = s.value(QStringLiteral("spelling/language")).toString();
    if (SpellChecker::builtIn() && !language.isEmpty() && language != m_language) {
        m_language = language;
        const QString before = m_spell->language();
        m_spell->load(language);
        if (m_spell->language() != language && !before.isEmpty())
            m_spell->load(before);	// not here
        rebuildDictionaryMenu();
    }

    const InputFormats formats = InputFormats::load(s);
    if (!(formats == m_formats)) {
        m_formats = formats;
        m_console->formatsChanged();
        for (WorldTab *tab : std::as_const(m_worldTabs))
            tab->formatsChanged();
    }
    const Watchfor watchfor = Watchfor::load(s);
    if (watchfor.tfCommands() != m_watchfor.tfCommands()) {
        m_watchfor = watchfor;
        applyWatchfor();
    }
    const QList<HighlightRule> rules = Highlights::load(s);
    if (rules != m_rules) {
        m_rules = rules;
        applyHighlights();
    }
    const QList<CommandButton> buttons = CommandButtons::load(s);
    const QList<CommandMacro> macros = CommandMacros::load(s);
    const bool newMacros = !(macros == m_macros), newButtons = !(buttons == m_buttons);
    m_macros = macros;
    m_buttons = buttons;
    if (newMacros)
        rebuildMacros();	// the button bar too
    else if (newButtons)
        rebuildButtonBar();

    // the other one made QtFugue's own tfrc, from the one both had read
    if (!m_tfrcSaveTo.isEmpty() && m_tfrcPath != m_tfrcSaveTo && QFileInfo(m_tfrcSaveTo).isFile())
        m_tfrcPath = m_tfrcSaveTo;
    TfrcFile tfrc;
    if (!tfrc.load(m_tfrcPath))
        tfrc = m_tfrcKnown;	// gone, or being replaced
    const QStringList commands = tfrc.highlightCommands(m_tfrcKnown);
    for (const QString &c : commands)
        runCommand(c);
    reloadWorlds(Worlds::load(s), tfrc);
    // Anything else in it could be a command that isn't for twice.
    if (tfrc.otherLines() != m_tfrcKnown.otherLines())
        m_console->appendNote(tr("---- %1 was changed elsewhere. Its worlds and highlights are in "
                                 "use now, the rest when QtFugue starts again ----")
                                  .arg(QDir::toNativeSeparators(m_tfrcPath)));
    m_tfrcKnown = tfrc;
    m_reloading = false;
}

void MainWindow::reloadWorlds(const QList<WorldDef> &own, const TfrcFile &tfrc)
{
    AppSettings s;
    const QList<WorldDef> before = m_tfrcKnown.worlds() + m_ownWorlds;
    QList<WorldDef> now = tfrc.worlds();
    Worlds::loadOptions(s, &now);
    now += own;
    auto find = [](const QList<WorldDef> &list, const QString &name) -> const WorldDef * {
        for (const WorldDef &w : list)
            if (key(w.name) == key(name))
                return &w;
        return nullptr;
    };
    const QHash<QString, Worlds::Options> options = Worlds::allOptions(s);
    bool changed = options != m_worldOptions || before.size() != now.size();
    m_worldOptions = options;
    for (const WorldDef &w : std::as_const(now)) {
        const WorldDef *old = find(before, w.name);
        changed = changed || !old || !old->sameForTf(w) || !old->sameCredentials(w);
    }
    if (!changed)
        return;
    for (const WorldDef &old : before) {
        const WorldTab *tab = tabFor(old.name, false);
        // one that is connected here stays until QtFugue starts again
        if (!find(now, old.name) && (!tab || tab->state() == WorldTab::NotConnected))
            runCommand(Worlds::undefineCommand(old.name));
    }
    for (const WorldDef &w : std::as_const(now)) {
        const WorldDef *old = find(before, w.name);
        if (!old || !old->sameForTf(w))
            runCommand(Worlds::defineCommand(w));
    }
    m_ownWorlds = own;
    for (WorldDef &w : now) {	// as worldsToEdit() has them
        if (!w.inPasswordManager)
            continue;
        PasswordStore::Credentials c;
        QString error;
        if (!PasswordStore::available() || !PasswordStore::read(w.name, &c, &error)) {
            const Engine::Credentials known = m_credentials.value(key(w.name));
            c = {known.character, known.password};
        }
        w.character = c.character;
        w.password = c.password;
    }
    updateEngineWorlds(now);
}

// ---- sounds ----

void MainWindow::createSoundMenu(QMenu *options)
{
    options->addSeparator();
    QMenu *menu = options->addMenu(tr("Soun&ds"));
    menu->setObjectName(QStringLiteral("soundMenu"));
    QAction *mute = menu->addAction(tr("&Mute"));
    mute->setObjectName(QStringLiteral("muteSounds"));
    mute->setCheckable(true);
    mute->setChecked(m_sound->muted());
    connect(mute, &QAction::toggled, m_sound, &SoundPlayer::setMuted);
    QAction *background = menu->addAction(tr("&Only When QtFugue Isn't the Active Window"));
    background->setObjectName(QStringLiteral("soundsInBackground"));
    background->setCheckable(true);
    background->setChecked(m_sound->onlyInBackground());
    connect(background, &QAction::toggled, m_sound, &SoundPlayer::setOnlyInBackground);
    QMenu *volume = menu->addMenu(tr("&Volume"));
    volume->setObjectName(QStringLiteral("soundVolume"));
    auto *group = new QActionGroup(volume);
    for (int v : {100, 75, 50, 25}) {
        QAction *a = volume->addAction(tr("%1%").arg(v));
        a->setData(v);
        a->setCheckable(true);
        a->setChecked(m_sound->volume() == v);
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, v] { m_sound->setVolume(v); });
    }
    menu->addSeparator();
    QAction *open = menu->addAction(tr("Open Sounds &Folder"));
    open->setObjectName(QStringLiteral("openSoundsFolder"));
    connect(open, &QAction::triggered, this, [this] {
        QDir().mkpath(m_sound->folder());
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(m_sound->folder())))
            QMessageBox::warning(this, tr("Sounds"),
                                 tr("Couldn't open %1.").arg(QDir::toNativeSeparators(m_sound->folder())));
    });
    QAction *choose = menu->addAction(tr("&Choose Sounds Folder..."));
    choose->setObjectName(QStringLiteral("chooseSoundsFolder"));
    connect(choose, &QAction::triggered, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Sounds Folder"), m_sound->folder());
        if (!dir.isEmpty())
            m_sound->setFolder(dir);
    });
}

void MainWindow::createDockMenu(QMenu *options)
{
    const QList<QPair<QString, QString>> choices = {
        {QStringLiteral("badge"), tr("Show a Badge")},
        {QStringLiteral("bounce"), tr("Show a Badge and Bounce Briefly")},
        {QStringLiteral("keepBouncing"), tr("Show a Badge and Keep Bouncing")},
        {QStringLiteral("nothing"), tr("Do Nothing")},
    };
    const QString setting = QStringLiteral("window/dockNotice");
    m_dockNotice = AppSettings().value(setting).toString();
    if (std::none_of(choices.begin(), choices.end(), [this](const auto &c) { return c.first == m_dockNotice; }))
        m_dockNotice = choices.first().first;
    QMenu *menu = options->addMenu(tr("Dock Icon When Text Arrives"));
    menu->setObjectName(QStringLiteral("dockMenu"));
    auto *group = new QActionGroup(menu);
    for (const auto &c : choices) {
        QAction *a = menu->addAction(c.second);
        a->setData(c.first);
        a->setCheckable(true);
        a->setChecked(c.first == m_dockNotice);
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, setting, id = c.first] {
            m_dockNotice = id;
            AppSettings().setValue(setting, id);
        });
    }
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive || m_dockTabs.isEmpty())
            return;
        m_dockTabs.clear();
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        qApp->setBadgeNumber(0);
#endif
    });
}

// Says in tf's tab why a sound can't be played; a trigger may ask for it
// often, so once a minute for each.
void MainWindow::soundProblem(const QString &name, const QString &problem)
{
    if (problem.isEmpty())
        return;
    QElapsedTimer &said = m_soundProblems[name];
    if (said.isValid() && said.elapsed() < 60000)
        return;
    said.start();
    StyledLine line;
    line.text = (QStringLiteral("% ") + problem).toUtf8();
    m_console->appendLine(line, false);
    markActivity(m_console);
}

void MainWindow::applyHighlights()
{
    const QStringList cmds = Highlights::tfCommands(m_rules);
    for (const QString &c : cmds)
        runCommand(c);
}

void MainWindow::editHighlights()
{
    TfrcFile tfrc;
    tfrc.load(m_tfrcPath);
    tfrc.setSaveTo(m_tfrcSaveTo);
    HighlightDialog dlg(tfrc.highlights() + m_rules, m_worlds, &m_style,
                        tfrc.exists() ? tfrc.savePath() : QString(), this);
    dlg.setSounds(m_sound->sounds(),
                  tr("Sound files in %1").arg(QDir::toNativeSeparators(m_sound->folder())),
                  [this](const QString &name, int volume) {
                      const QString problem = m_sound->preview(name, volume);
                      if (!problem.isEmpty())
                          QMessageBox::warning(QApplication::activeWindow(), tr("Sounds"), problem);
                  });
    dlg.setApplier([this, &dlg, &tfrc](const QList<HighlightRule> &rules) {
        QList<HighlightRule> saved;
        if (!saveHighlights(&tfrc, rules, &saved))
            return false;
        dlg.setRules(saved);
        return true;
    });
    dlg.exec();
}

// The .tfrc's rules go back into the .tfrc, the others into QtFugue's
// settings; then the running tf is brought in line with both.
bool MainWindow::saveHighlights(TfrcFile *tfrc, const QList<HighlightRule> &rules,
                                QList<HighlightRule> *saved)
{
    QList<HighlightRule> mine, theirs;
    for (const HighlightRule &r : rules)
        (r.inTfrc ? theirs : mine) << r;
    AppSettings s;
    if (!mayReplace(Highlights::load(s) == m_rules, tr("Highlights")))
        return false;
    QStringList tfCommands;
    if (tfrc->exists()) {
        QString error;
        // fails if the file changed since the dialog read it
        if (!tfrc->save(theirs, &tfCommands, &error)) {
            QMessageBox::warning(this, tr("Highlights"), error);
            return false;
        }
        m_tfrcPath = tfrc->path();	// moved, if this was the first save
        tfrcSaved();
    } else if (!theirs.isEmpty()) {
        QMessageBox::warning(this, tr("Highlights"), tr("There is no .tfrc to save rules in."));
        return false;
    }
    for (const QString &c : std::as_const(tfCommands))
        runCommand(c);
    Highlights::save(s, mine);
    m_rules = Highlights::load(s);	// as another QtFugue's are compared with
    applyHighlights();
    *saved = tfrc->highlights() + m_rules;
    return true;
}

void MainWindow::highlightText(const QString &text)
{
    const HighlightRule rule = HighlightRule::forText(text);
    AppSettings s;
    m_rules = Highlights::load(s);	// with what another QtFugue added
    // highlighted before: keep that rule's look, and turn it on
    const auto old = std::find_if(m_rules.begin(), m_rules.end(), [&rule](const HighlightRule &r) {
        return r.world.isEmpty() && r.caseInsensitive
            && r.pattern.compare(rule.pattern, Qt::CaseInsensitive) == 0;
    });
    if (old == m_rules.end())
        m_rules << rule;
    else
        old->enabled = true;
    Highlights::save(s, m_rules);
    applyHighlights();
    if (WorldTab *tab = currentTab())
        tab->appendNote(tr("---- New lines will show \"%1\" highlighted; "
                           "Options > Highlights changes or removes it ----").arg(text));
}

// ---- macros ----

void MainWindow::editMacros()
{
    QList<HotKeyEdit::Used> used = usedKeys();
    for (const CommandButton &b : std::as_const(m_buttons))
        used.append({HotKeyEdit::fromSetting(b.key), tr("the button %1").arg(b.label), true, b.world});
    MacrosDialog dlg(m_macros, &m_style, used, m_worlds, this);
    AppSettings s;
    do {
        if (dlg.exec() != QDialog::Accepted)
            return;
        s.sync();	// reads what another QtFugue saved
    } while (!mayReplace(CommandMacros::load(s) == m_macros, tr("Macros")));
    m_macros = dlg.macros();
    for (CommandMacro &m : m_macros)
        m.name = m.name.trimmed();
    CommandMacros::save(s, m_macros);
    m_macros = CommandMacros::load(s);
    rebuildMacros();
    for (const CommandMacro &m : std::as_const(m_macros))
        if (m.onButtonBar)
            m_buttonBar->setVisible(true);	// as after Command Buttons
}

void MainWindow::rebuildMacros()
{
    qDeleteAll(m_macroActions);	// also takes them off the menu and the bar
    m_macroActions.clear();
    for (int i = 0; i < m_macros.size(); ++i) {
        const CommandMacro &m = m_macros.at(i);
        auto *a = new QAction(m.name, this);
        a->setCheckable(true);
        a->setObjectName(QStringLiteral("macro:") + m.name);
        a->setData(tr("Send one at a time: %1").arg(m.commandList().join(QStringLiteral("; "))));	// the tip
        a->setAutoRepeat(false);	// held down, its key runs it once
        addAction(a);	// works with the button bar hidden; InputBox looks here too
        connect(a, &QAction::triggered, this, [this, i] { runMacro(i); });
        m_macroActions << a;
    }
    rebuildButtonBar();
    if (m_macroMenu)
        rebuildMacroMenu();
    updateMacroActions();
}

void MainWindow::rebuildMacroMenu()
{
    m_macroMenu->clear();
    if (m_macroActions.isEmpty()) {
        QAction *none = m_macroMenu->addAction(tr("No macros defined (Options › Macros...)"));
        none->setEnabled(false);
    }
    m_macroMenu->addActions(m_macroActions);
    m_macroMenu->addSeparator();
    m_macroMenu->addAction(m_stopMacroAction);
    QAction *edit = m_macroMenu->addAction(tr("&Edit Macros..."));
    connect(edit, &QAction::triggered, this, &MainWindow::editMacros);
}

// A macro's action is checked while it runs in the current tab's world;
// Stop Macro works there too.
void MainWindow::updateMacroActions()
{
    WorldTab *tab = currentTab();
    MacroRun *run = tab ? m_runs.value(key(tab->world())) : nullptr;
    for (int i = 0; i < m_macroActions.size(); ++i)
        m_macroActions.at(i)->setChecked(run && run->macro().name == m_macros.at(i).name);
    if (m_stopMacroAction)
        m_stopMacroAction->setEnabled(run != nullptr || m_shellRunning);
}

void MainWindow::runMacro(int index)
{
    if (index < 0 || index >= m_macros.size())
        return;
    const CommandMacro macro = m_macros.at(index);
    WorldTab *tab = currentTab();
    const QString world = tab ? tab->world() : QString();
    if (MacroRun *running = m_runs.value(key(world))) {
        if (running->macro().name == macro.name) {	// run again: stop it
            running->stop();
            return;
        }
        const auto answer = QMessageBox::question(
            this, tr("Macros"),
            tr("%1 is running. Stop it and run %2?").arg(running->macro().name, macro.name),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes) {
            updateMacroActions();
            return;
        }
        running->stop();
    }
    auto *run = new MacroRun(macro, world, [this, world](const QString &c) {
        m_engine->sendLine(world, c);
    }, this);
    m_runs.insert(key(world), run);
    connect(run, &MacroRun::finished, this, [this, run](MacroRun::Outcome o, const QString &seen) {
        macroFinished(run, o, seen);
    });
    updateMacroActions();
    run->start();
    if (tab)
        tab->focusInput();
}

// Stops /sh's command first: tf, and so any macro, waits for it.
void MainWindow::stopMacro()
{
    if (m_shellRunning) {
        m_engine->stopShell();
        return;
    }
    WorldTab *tab = currentTab();
    if (MacroRun *run = tab ? m_runs.value(key(tab->world())) : nullptr)
        run->stop();
}

void MainWindow::macroFinished(MacroRun *run, MacroRun::Outcome outcome, const QString &seen)
{
    if (m_runs.value(key(run->world())) == run)
        m_runs.remove(key(run->world()));
    const QString name = run->macro().name;
    const QString count = tr("%1 of %2 commands sent").arg(run->sent()).arg(run->total());
    QString text;
    switch (outcome) {
    case MacroRun::Done:
        text = tr("% Macro %1 finished.").arg(name);
        break;
    case MacroRun::StopWordSeen:
        text = tr("% Macro %1 stopped: \"%2\" appeared (%3).").arg(name, seen, count);
        QApplication::beep();
        break;
    case MacroRun::Stopped:
        text = tr("% Macro %1 stopped (%2).").arg(name, count);
        break;
    case MacroRun::Disconnected:
        text = tr("% Macro %1 stopped: the world disconnected (%2).").arg(name, count);
        break;
    }
    if (WorldTab *tab = tabFor(run->world(), false)) {	// not a tab closed meanwhile
        StyledLine line;
        line.text = text.toUtf8();
        tab->appendLine(line, false);	// QtFugue's note: not in the saved output
        markActivity(tab);
    }
    run->deleteLater();
    updateMacroActions();
}

// ---- tf's status line ----

void MainWindow::setStatusLine(int row, int rows, const StyledLine &line)
{
    auto *layout = static_cast<QVBoxLayout *>(m_statusArea->layout());
    const int before = m_statusArea->isHidden() ? 0 : m_statusRows.size();
    while (m_statusRows.size() < rows) {
        auto *label = new QLabel;
        label->setTextFormat(Qt::RichText);
        label->setFont(m_style.font());
        // as wide as tf made it, but never widening the window
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        // what's left of a character goes on the left: the clock meets the edge
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        layout->addWidget(label);
        m_statusRows << label;
        m_statusLines << StyledLine();
    }
    while (m_statusRows.size() > rows) {
        delete m_statusRows.takeLast();
        m_statusLines.removeLast();
    }
    m_statusArea->setVisible(rows > 0);
    if (rows != before)
        m_resizeTimer->start();	// the output got shorter or taller: tell tf
    if (row < 0 || row >= rows)
        return;
    m_statusLines[row] = line;
    m_statusRows[row]->setText(m_style.html(line));
}

// tf's colours are drawn on tf's background, as in the output
void MainWindow::applyStatusStyle()
{
    QPalette pal = m_statusArea->palette();
    pal.setColor(QPalette::Window, m_style.background());
    m_statusArea->setPalette(pal);
    for (int i = 0; i < m_statusRows.size(); ++i) {
        m_statusRows[i]->setFont(m_style.font());
        m_statusRows[i]->setText(m_style.html(m_statusLines.at(i)));
    }
}

// ---- worlds ----

void MainWindow::startWorlds()
{
    AppSettings s;
    const QHash<QString, Worlds::Options> options = m_worldOptions = Worlds::allOptions(s);
    QSet<QString> verify;
    QHash<QString, QString> trusted;
    for (auto it = options.constBegin(); it != options.constEnd(); ++it) {
        if (it->verifyCertificate)
            verify.insert(it.key());
        if (!it->trustedCertificate.isEmpty())
            trusted.insert(it.key(), it->trustedCertificate);
        if (it->inPasswordManager && PasswordStore::available()) {
            PasswordStore::Credentials c;
            QString error;
            if (PasswordStore::read(it.key(), &c, &error))
                m_credentials.insert(it.key().toLower(), {c.character, c.password});
            else if (!error.isEmpty())
                m_worldProblems << tr("%1: %2").arg(it.key(), error);
        }
    }
    for (const WorldDef &w : std::as_const(m_ownWorlds))
        if (!w.inPasswordManager)
            m_credentials.insert(w.name.toLower(), {w.character, w.password});
    m_engine->setCertificateChecks(verify, trusted);
    m_engine->setCredentials(m_credentials);
    // QtFugue's own worlds, after the .tfrc's (tf reads input once started)
    for (const WorldDef &w : std::as_const(m_ownWorlds))
        runCommand(Worlds::defineCommand(w));
    if (!m_worldProblems.isEmpty()) {
        QTimer::singleShot(0, this, [this] {
            QMessageBox::warning(this, tr("Worlds"),
                                 tr("Couldn't read the characters and passwords of these worlds "
                                    "from %1, so they won't log in by themselves:\n\n%2")
                                     .arg(PasswordStore::name(), m_worldProblems.join(QLatin1Char('\n'))));
        });
    }
}

QList<WorldDef> MainWindow::worldsToEdit(const TfrcFile &tfrc) const
{
    QList<WorldDef> theirs = tfrc.worlds();
    AppSettings s;
    Worlds::loadOptions(s, &theirs);
    QList<WorldDef> all = theirs + m_ownWorlds;
    for (WorldDef &w : all) {
        w.originalName = w.name;
        // the login as QtFugue hands it to tf, where it keeps one
        if (w.inPasswordManager) {
            const Engine::Credentials c = m_credentials.value(w.name.toLower());
            w.character = c.character;
            w.password = c.password;
        }
    }
    return all;
}

void MainWindow::editWorlds()
{
    TfrcFile tfrc;
    tfrc.load(m_tfrcPath);
    tfrc.setSaveTo(m_tfrcSaveTo);
    QList<WorldDef> shown = worldsToEdit(tfrc);
    WorldsDialog dlg(shown, &m_style, tfrc.exists() ? tfrc.savePath() : QString(), this);
    dlg.setApplier([this, &dlg, &tfrc, &shown](const QList<WorldDef> &worlds) {
        if (!saveWorlds(&tfrc, shown, worlds))
            return false;
        shown = worldsToEdit(tfrc);
        dlg.setWorlds(shown);
        return true;
    });
    dlg.exec();
}

void MainWindow::addWorld()
{
    TfrcFile tfrc;
    tfrc.load(m_tfrcPath);
    tfrc.setSaveTo(m_tfrcSaveTo);
    const QList<WorldDef> before = worldsToEdit(tfrc);
    AddWorldDialog dlg(before, &m_style, this);
    dlg.setApplier([&](WorldDef w) {
        w.inTfrc = tfrc.exists();	// as in WorldsDialog
        return saveWorlds(&tfrc, before, before + QList<WorldDef>{w});
    });
    dlg.exec();
}

void MainWindow::rebuildDeleteWorldMenu()
{
    TfrcFile tfrc;
    tfrc.load(m_tfrcPath);
    m_deleteWorldMenu->clear();
    const QList<WorldDef> worlds = worldsToEdit(tfrc);
    for (const WorldDef &w : worlds) {
        // a "&" in a name isn't a shortcut's
        QAction *a = m_deleteWorldMenu->addAction(
            QString(w.name).replace(QLatin1Char('&'), QLatin1String("&&")) + QStringLiteral("..."));
        connect(a, &QAction::triggered, this, [this, name = w.name] { deleteWorld(name); });
    }
    if (worlds.isEmpty())
        m_deleteWorldMenu->addAction(tr("No worlds to delete"))->setEnabled(false);
}

void MainWindow::deleteWorld(const QString &name)
{
    TfrcFile tfrc;
    tfrc.load(m_tfrcPath);
    tfrc.setSaveTo(m_tfrcSaveTo);
    const QList<WorldDef> before = worldsToEdit(tfrc);
    QList<WorldDef> after = before;
    after.removeIf([&](const WorldDef &w) { return key(w.name) == key(name); });
    WorldTab *tab = tabFor(name, false);
    const bool connected = tab && tab->state() != WorldTab::NotConnected;
    QMessageBox box(QMessageBox::Question, tr("Delete World"), tr("Delete %1?").arg(name),
                    QMessageBox::Cancel, this);
    box.setTextFormat(Qt::PlainText);
    box.setInformativeText((connected ? tr("It is connected, and will be disconnected.") + QLatin1Char(' ') : QString())
                           + tr("Its address, character and password are deleted. The text it sent "
                                "stays in its saved output."));
    QPushButton *yes = box.addButton(tr("&Delete World"), QMessageBox::DestructiveRole);
    yes->setObjectName(QStringLiteral("delete"));
    box.setDefaultButton(QMessageBox::Cancel);
    box.setEscapeButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != yes)
        return;
    if (connected)
        runCommand(QStringLiteral("/dc ") + name);
    saveWorlds(&tfrc, before, after);
}

// The .tfrc's worlds go back into the .tfrc, the others into QtFugue's
// settings, logins into the password manager where asked; then the running
// tf is brought in line.
bool MainWindow::saveWorlds(TfrcFile *tfrc, const QList<WorldDef> &before, const QList<WorldDef> &worlds)
{
    QList<WorldDef> theirs;	// the .tfrc's
    for (const WorldDef &w : worlds)
        if (w.inTfrc)
            theirs << w;
    if (!theirs.isEmpty() && !tfrc->exists()) {
        QMessageBox::warning(this, tr("Worlds"), tr("There is no .tfrc to save worlds in."));
        return false;
    }
    auto find = [](const QList<WorldDef> &list, const QString &name) -> const WorldDef * {
        for (const WorldDef &w : list)
            if (!name.isEmpty() && w.originalName.compare(name, Qt::CaseInsensitive) == 0)
                return &w;
        return nullptr;
    };

    AppSettings s;
    if (!mayReplace(sameOwnWorlds(s), tr("Worlds")))
        return false;
    // the password manager first: if it refuses, nothing else has changed
    QString error;
    // (built without one, a world set to use it by a build with one keeps
    // that setting, and its login stays where it is)
    for (const WorldDef &w : worlds) {
        if (!w.inPasswordManager || !PasswordStore::available())
            continue;
        const WorldDef *old = find(before, w.originalName);
        if (old && old->inPasswordManager && old->name == w.name && old->sameCredentials(w))
            continue;
        if (!PasswordStore::write(w.name, {w.character, w.password}, &error)) {
            QMessageBox::warning(this, tr("Worlds"),
                                 tr("Couldn't save %1's character and password in %2: %3")
                                     .arg(w.name, PasswordStore::name(), error));
            return false;
        }
    }
    if (tfrc->exists() && !tfrc->saveWorlds(theirs, &error)) {
        QMessageBox::warning(this, tr("Worlds"), error);
        return false;
    }
    if (tfrc->exists()) {
        m_tfrcPath = tfrc->path();	// moved, if this was the first save
        tfrcSaved();
    }
    Worlds::save(s, worlds);
    m_ownWorlds = Worlds::load(s);	// as another QtFugue's are compared with
    m_worldOptions = Worlds::allOptions(s);
    // characters and passwords no longer kept where they were
    for (const WorldDef &old : before) {
        if (!old.inPasswordManager || !PasswordStore::available())
            continue;
        const WorldDef *now = find(worlds, old.originalName);
        if (!now || !now->inPasswordManager || now->name != old.name)
            PasswordStore::remove(old.name, &error);	// a stale entry does no harm
    }

    // the running tf
    for (const WorldDef &old : before) {
        const WorldDef *now = find(worlds, old.originalName);
        if (!now || now->name.compare(old.name, Qt::CaseInsensitive) != 0)
            runCommand(Worlds::undefineCommand(old.name));
    }
    for (const WorldDef &w : worlds) {
        const WorldDef *old = find(before, w.originalName);
        if (!old || !old->sameForTf(w))
            runCommand(Worlds::defineCommand(w));
    }
    updateEngineWorlds(worlds);
    return true;
}

void MainWindow::updateEngineWorlds(const QList<WorldDef> &worlds)
{
    QSet<QString> verify;
    QHash<QString, QString> trusted;
    m_credentials.clear();
    for (const WorldDef &w : worlds) {
        if (w.verifyCertificate)
            verify.insert(w.name);
        if (!w.trustedCertificate.isEmpty())
            trusted.insert(w.name, w.trustedCertificate);
        // every listed world's login, as shown: an edit reaches tf at once
        m_credentials.insert(w.name.toLower(), {w.character, w.password});
    }
    m_engine->setCertificateChecks(verify, trusted);
    m_engine->setCredentials(m_credentials);
}

void MainWindow::editWatchfor()
{
    WatchforDialog dlg(m_watchfor, &m_style, this);
    AppSettings s;
    do {
        if (dlg.exec() != QDialog::Accepted)
            return;
        s.sync();	// reads what another QtFugue saved
    } while (!mayReplace(Watchfor::load(s).tfCommands() == m_watchfor.tfCommands(), tr("Watchfor Names")));
    m_watchfor = dlg.watchfor();
    m_watchfor.save(s);
    applyWatchfor();
}

void MainWindow::editTfrc()
{
    TfrcFile tfrc;
    tfrc.load(m_tfrcPath);
    // where saves go: QtFugue's own tfrc, unless --config named a file
    QString saveTo = m_tfrcSaveTo;
    if (saveTo.isEmpty())
        saveTo = m_tfrcPath.isEmpty() ? Paths::tfrc() : m_tfrcPath;
    tfrc.setSaveTo(saveTo);
    TfrcEditor dlg(&tfrc, &m_style, m_libDir + QStringLiteral("/tf-help"), this);
    if (dlg.exec() == QDialog::Accepted && tfrc.exists()) {
        m_tfrcPath = tfrc.path();
        tfrcSaved();
    }
}

void MainWindow::applyWatchfor()
{
    for (const QString &c : m_watchfor.tfCommands())
        runCommand(c);
}

void MainWindow::editInputFormats()
{
    InputFormatsDialog dlg(m_formats, this);
    AppSettings s;
    do {
        if (dlg.exec() != QDialog::Accepted)
            return;
        s.sync();	// reads what another QtFugue saved
    } while (!mayReplace(InputFormats::load(s) == m_formats, tr("Input Formats")));
    m_formats = dlg.formats();
    m_formats.save(s);
    m_console->formatsChanged();
    for (WorldTab *tab : std::as_const(m_worldTabs))
        tab->formatsChanged();
}

void MainWindow::editButtons()
{
    QList<HotKeyEdit::Used> used = usedKeys();
    for (const CommandMacro &m : std::as_const(m_macros))
        used.append({HotKeyEdit::fromSetting(m.key), tr("the macro %1").arg(m.name), true, m.world});
    ButtonsDialog dlg(m_buttons, used, m_worlds, this);
    AppSettings s;
    do {
        if (dlg.exec() != QDialog::Accepted)
            return;
        s.sync();	// reads what another QtFugue saved
    } while (!mayReplace(CommandButtons::load(s) == m_buttons, tr("Command Buttons")));
    CommandButtons::save(s, dlg.buttons());
    m_buttons = CommandButtons::load(s);
    rebuildButtonBar();
    m_buttonBar->setVisible(true);
}

void MainWindow::rebuildButtonBar()
{
    qDeleteAll(m_buttonActions);
    m_buttonActions.clear();
    m_buttonBar->clear();
    for (const CommandButton &b : std::as_const(m_buttons)) {
        auto *a = new QAction(b.label, this);
        a->setObjectName(QStringLiteral("button:") + b.label);
        m_buttonActions << a;
        m_buttonBar->addAction(a);
        a->setData(tr("Send: %1").arg(b.command));	// the tip
        a->setAutoRepeat(false);	// its key held down sends once
        addAction(a);	// works with the button bar hidden; InputBox looks here too
        connect(a, &QAction::triggered, this, [this, b] { runButton(b); });
    }
    m_macroSeparator = m_buttonBar->addSeparator();
    for (int i = 0; i < m_macros.size(); ++i)
        if (m_macros.at(i).onButtonBar)
            m_buttonBar->addAction(m_macroActions.at(i));
    m_editSeparator = m_buttonBar->addSeparator();
    QAction *edit = m_buttonBar->addAction(tr("Edit Buttons..."));
    connect(edit, &QAction::triggered, this, &MainWindow::editButtons);
    showForWorld();
}

void MainWindow::showForWorld()
{
    const WorldTab *tab = currentTab();
    const QString current = tab ? key(tab->world()) : QString();
    struct Item {
        QAction *action;
        QKeySequence key;
        QString world;
        bool here;
    };
    QList<Item> items;
    auto add = [&](QAction *a, const QString &k, const QString &world) {
        items.append({a, HotKeyEdit::fromSetting(k), world, world.isEmpty() || key(world) == current});
    };
    for (int i = 0; i < m_buttonActions.size(); ++i)
        add(m_buttonActions.at(i), m_buttons.at(i).key, m_buttons.at(i).world);
    for (int i = 0; i < m_macroActions.size(); ++i)
        add(m_macroActions.at(i), m_macros.at(i).key, m_macros.at(i).world);
    QList<QKeySequence> own;	// keys of this world's
    for (const Item &i : std::as_const(items))
        if (i.here && !i.world.isEmpty() && !i.key.isEmpty())
            own << i.key;
    for (const Item &i : std::as_const(items)) {
        const bool hasKey = i.here && !i.key.isEmpty() && (!i.world.isEmpty() || !own.contains(i.key));
        i.action->setVisible(i.here);
        i.action->setShortcut(hasKey ? i.key : QKeySequence());
        const QString tip = i.action->data().toString();
        i.action->setToolTip(hasKey ? tr("%1 (%2)").arg(tip, i.key.toString(QKeySequence::NativeText)) : tip);
    }
    const auto visible = [](const QAction *a) { return a->isVisible(); };
    const bool buttons = std::any_of(m_buttonActions.cbegin(), m_buttonActions.cend(), visible);
    bool macros = false;
    for (int i = 0; i < m_macroActions.size(); ++i)
        macros = macros || (m_macros.at(i).onButtonBar && m_macroActions.at(i)->isVisible());
    m_macroSeparator->setVisible(buttons && macros);
    m_editSeparator->setVisible(buttons || macros);
}

QList<HotKeyEdit::Used> MainWindow::usedKeys() const
{
    QList<HotKeyEdit::Used> used;
    // the menus, and the letters that open them
    const auto actions = findChildren<QAction *>();
    for (const QAction *a : actions) {
        if (m_buttonActions.contains(a) || m_macroActions.contains(a))
            continue;
        const QString name = a->text().section(QLatin1Char('\t'), 0, 0).remove(QLatin1Char('&'));
        const auto keys = a->shortcuts();
        for (const QKeySequence &k : keys)
            used.append({k, name});
    }
    const auto menus = menuBar()->actions();
    for (const QAction *a : menus)
        used.append({QKeySequence::mnemonic(a->text()),
                     tr("the %1 menu").arg(QString(a->text()).remove(QLatin1Char('&')))});
    for (int m = 0; m < InputFormats::ModeCount; ++m)
        used.append({QKeySequence(QStringLiteral("Ctrl+%1").arg(m + 1)),
                     InputFormats::modeName(InputFormats::Mode(m))});
    // what the input box does with keys: its own, then every text box's
    const QString editing = tr("editing what you type");
#ifdef Q_OS_MACOS
    const QString control = QStringLiteral("Meta+");	// the Control key
    for (const char *k : {"Meta+F", "Meta+Alt+P", "Meta+Alt+N"})
        used.append({QKeySequence(QLatin1String(k)), editing});
#else
    const QString control = QStringLiteral("Ctrl+");
    for (const char *k : {"Alt+P", "Alt+N", "Alt+B", "Alt+D", "Alt+F"})
        used.append({QKeySequence(QLatin1String(k)), editing});
#endif
    for (const char *k : {"A", "B", "D", "E", "K", "N", "P", "T", "U", "W"})
        used.append({QKeySequence(control + QLatin1String(k)), editing});
    for (const char *k : {"Alt+Backspace", "Ctrl+Return", "Ctrl+Enter", "Alt+Return", "Alt+Enter"})
        used.append({QKeySequence(QLatin1String(k)), editing});
    for (auto k : {QKeySequence::Copy, QKeySequence::Cut, QKeySequence::Paste, QKeySequence::Undo,
                   QKeySequence::Redo, QKeySequence::SelectAll, QKeySequence::MoveToNextWord,
                   QKeySequence::MoveToPreviousWord, QKeySequence::MoveToStartOfLine,
                   QKeySequence::MoveToEndOfLine, QKeySequence::MoveToStartOfBlock,
                   QKeySequence::MoveToEndOfBlock, QKeySequence::MoveToStartOfDocument,
                   QKeySequence::MoveToEndOfDocument, QKeySequence::SelectNextWord,
                   QKeySequence::SelectPreviousWord, QKeySequence::SelectStartOfLine,
                   QKeySequence::SelectEndOfLine, QKeySequence::SelectStartOfBlock,
                   QKeySequence::SelectEndOfBlock, QKeySequence::SelectStartOfDocument,
                   QKeySequence::SelectEndOfDocument, QKeySequence::DeleteStartOfWord,
                   QKeySequence::DeleteEndOfWord, QKeySequence::DeleteEndOfLine,
                   QKeySequence::DeleteCompleteLine}) {
        const auto keys = QKeySequence::keyBindings(k);
        for (const QKeySequence &s : keys)
            used.append({s, editing});
    }
    return used;
}

void MainWindow::runButton(const CommandButton &button)
{
    WorldTab *tab = currentTab();
    const QString world = tab ? tab->world() : QString();
    // several commands: one per line, or separated by %; as in tf
    QString all = button.command;
    all.replace(QStringLiteral("%;"), QStringLiteral("\n"));
    const QStringList cmds = all.split(QLatin1Char('\n'));
    for (const QString &c : cmds)
        if (!c.trimmed().isEmpty())
            m_engine->sendLine(world, c.trimmed());
    if (tab)
        tab->focusInput();
}
