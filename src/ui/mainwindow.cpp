// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"

#include "worldtab.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFontDialog>
#include <QInputDialog>
#include <QKeySequence>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>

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
    setCentralWidget(m_tabs);

    m_console = new WorldTab(QString(), &m_style, m_tabs);
    connect(m_console, &WorldTab::lineEntered, m_engine, &Engine::sendLine);
    m_tabs->addTab(m_console, tr("tf"));
    m_tabs->setTabToolTip(0, tr("TinyFugue's own messages and commands"));
    // tf's own tab can't be closed
    m_tabs->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    m_tabs->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);

    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        if (WorldTab *tab = currentTab()) {
            m_unseen.remove(tab);
            updateTabTitle(tab);
            tab->focusInput();
        }
    });

    connect(m_engine, &Engine::lineReceived, this, &MainWindow::onLine);
    connect(m_engine, &Engine::promptChanged, this, &MainWindow::onPrompt);
    connect(m_engine, &Engine::worldEvent, this, &MainWindow::onWorldEvent);
    connect(m_engine, &Engine::bell, this, [] { QApplication::beep(); });
    connect(m_engine, &Engine::finished, this, &MainWindow::onEngineFinished);

    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(200);
    connect(m_resizeTimer, &QTimer::timeout, this, &MainWindow::sendScreenSize);

    createMenus();
    resize(1000, 700);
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
    QAction *clear = edit->addAction(tr("C&lear Output"));
    connect(clear, &QAction::triggered, this, [this] {
        if (WorldTab *tab = currentTab())
            tab->clearOutput();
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
        sendScreenSize();
    });
    QAction *next = view->addAction(tr("&Next Tab"));
    next->setShortcut(QKeySequence::NextChild);
    connect(next, &QAction::triggered, this,
            [this] { m_tabs->setCurrentIndex((m_tabs->currentIndex() + 1) % m_tabs->count()); });
    QAction *prev = view->addAction(tr("&Previous Tab"));
    prev->setShortcut(QKeySequence::PreviousChild);
    connect(prev, &QAction::triggered, this, [this] {
        m_tabs->setCurrentIndex((m_tabs->currentIndex() + m_tabs->count() - 1) % m_tabs->count());
    });

    QMenu *help = menuBar()->addMenu(tr("&Help"));
    QAction *tfhelp = help->addAction(tr("tf &Help"));
    connect(tfhelp, &QAction::triggered, this, [this] {
        m_tabs->setCurrentWidget(m_console);
        runCommand(QStringLiteral("/help"));
    });
    QAction *about = help->addAction(tr("&About QtFugue"));
    about->setMenuRole(QAction::AboutRole);
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(
            this, tr("About QtFugue"),
            tr("<p><b>QtFugue %1</b></p>"
               "<p>TinyFugue's engine with a Qt interface.</p>"
               "<p>TinyFugue is copyright 1993-2007 Ken Keys. "
               "QtFugue is free software under the GNU General Public License, "
               "version 3 or later.</p>")
                .arg(QApplication::applicationVersion()));
    });
}

void MainWindow::runCommand(const QString &command)
{
    m_engine->sendLine(QString(), command);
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
    auto *tab = new WorldTab(world, &m_style, m_tabs);
    connect(tab, &WorldTab::lineEntered, m_engine, &Engine::sendLine);
    m_worldTabs.insert(key(world), tab);
    m_tabs->addTab(tab, world);
    updateTabTitle(tab);
    return tab;
}

void MainWindow::onLine(const QString &world, const StyledLine &line)
{
    WorldTab *tab = tabFor(world, true);
    tab->appendLine(line);
    markActivity(tab);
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
    if (!isActiveWindow())
        QApplication::alert(this);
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
    m_tabs->tabBar()->setTabTextColor(i, m_unseen.contains(tab) ? palette().color(QPalette::Highlight)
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
        if (event == Engine::Disconnected)
            tab->setPrompt(StyledLine());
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
        QAction *none = m_connectMenu->addAction(tr("No worlds defined (use /addworld)"));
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
    m_worldTabs.remove(key(tab->world()));
    m_unseen.remove(tab);
    m_tabs->removeTab(index);
    tab->deleteLater();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_engineDone) {
        event->accept();
        return;
    }
    int connected = 0;
    for (WorldTab *tab : std::as_const(m_worldTabs))
        connected += tab->state() == WorldTab::Connected;
    if (connected > 0 && !m_closing) {
        const auto answer = QMessageBox::question(
            this, tr("Quit QtFugue"),
            tr("%n world(s) still connected. Disconnect and quit?", nullptr, connected),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    m_closing = true;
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
        m_engine->setScreenSize(c.width(), c.height());
    }
}
