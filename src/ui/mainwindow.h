// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/commandbutton.h"
#include "core/highlightrule.h"
#include "core/inputformat.h"
#include "core/tfrc.h"
#include "core/watchfor.h"
#include "core/worlddef.h"
#include "core/commandmacro.h"
#include "engine/engine.h"
#include "hotkeyedit.h"
#include "tfstyle.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QSet>

class HelpWindow;
class QAction;
class QLabel;
class QMenu;
class QTabWidget;
class QTimer;
class QToolBar;
class SoundPlayer;
class UpdateCheck;
class UpdateDialog;
class QFileSystemWatcher;
class SpellChecker;
class WorldTab;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Engine *engine, QWidget *parent = nullptr);
    // the .tfrc tf loaded, whose highlights the Highlights dialog shows;
    // saveTo: where saves to it go, when not back into it (TfrcFile::setSaveTo)
    // tf's library folder: its help file is there, for the tfrc editor
    void setLibDir(const QString &dir) { m_libDir = dir; }
    void setTfrcPath(const QString &path, const QString &saveTo = QString());
    // From now on, settings and tfrc changes that another QtFugue saves are
    // taken over here, without a word and without saving anything.
    void followSettings();
    // Looks for a newer release once a day, unless that is turned off.
    void startUpdateChecks();
    void editHighlights();
    void highlightText(const QString &text);	// adds a rule for it
    void editWorlds();
    void editButtons();
    void addWorld();
    void setStatusLine(int row, int rows, const StyledLine &line);
    void applyStatusStyle();

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;	// hover text, when off

private:
    WorldTab *tabFor(const QString &world, bool create);
    WorldTab *currentTab() const;
    void onLine(const QString &world, const StyledLine &line);
    void onPrompt(const QString &world, const StyledLine &prompt);
    void onWorldEvent(const QString &world, Engine::WorldEvent event);
    void onEngineFinished();
    void closeTab(int index);
    void updateTabTitle(WorldTab *tab);
    void markActivity(WorldTab *tab);
    void rebuildConnectMenu();
    void sendScreenSize();
    void createMenus();
    void createSoundMenu(QMenu *options);
    void createDockMenu(QMenu *options);	// on a Mac
    void markDock(WorldTab *tab);
    void soundProblem(const QString &name, const QString &problem);
    void runCommand(const QString &command);	// a tf command in tf's own tab
    void applyHighlights();
    // tfrc: the .tfrc as the dialog read it (or as last saved)
    bool saveHighlights(TfrcFile *tfrc, const QList<HighlightRule> &rules,
                        QList<HighlightRule> *saved);
    void editInputFormats();
    // names on the watchfor list, by tf-lib's watchfor.tf
    void editWatchfor();
    void applyWatchfor();
    void editTfrc();
    void rebuildButtonBar();
    void runButton(const CommandButton &button);
    // keys for buttons and macros: those QtFugue has a use for itself
    QList<HotKeyEdit::Used> usedKeys() const;
    // Shows the buttons and macros for the current tab's world, and gives
    // them their keys; a world's own button or macro has a key before one
    // for all worlds.
    void showForWorld();
    // macros: commands sent one at a time to a world, stopping at a stop word
    void editMacros();
    void rebuildMacros();	// the actions shared by the menu and the button bar
    void rebuildMacroMenu();
    void runMacro(int index);
    void stopMacro();
    void macroFinished(MacroRun *run, MacroRun::Outcome outcome, const QString &seen);
    void updateMacroActions();
    void saveSession();
    void saveSetting(const QString &name, const QVariant &value);	// not while reloading
    void reloadSettings();
    void reloadWorlds(const QList<WorldDef> &own, const TfrcFile &tfrc);
    void tfrcSaved();	// by this QtFugue: nothing to take over
    void showTheme(const Theme &theme);
    // Before a dialog's list is saved: whether to, when another QtFugue
    // changed the one it began with.  Asks, unless <same>.
    bool mayReplace(bool same, const QString &dialog);
    bool sameOwnWorlds(QSettings &settings) const;	// as when last read or saved here
    void restoreSession();
    void setHoverText(bool on);
    void checkForUpdates();	// when asked to
    void checkInBackground();	// if it is time to
    bool offerUpdate(const UpdateCheck &check, bool asked);	// false: there is none
    void showHelp(const QString &page);	// one of docs/, in the help window
    void setSpellCheckAsYouType(bool on);
    void checkSpelling();	// the current tab's input box, word by word
    void rebuildDictionaryMenu();
    void chooseDictionary(const QString &language);
    void downloadDictionary();	// asks which
    void rebuildThemeMenu();
    void chooseTheme(const QString &id);
    // worlds: QtFugue's own defined in tf, and what tf can't hold (whether
    // certificates are checked, logins in the password manager) handed to
    // the engine
    void startWorlds();
    QList<WorldDef> worldsToEdit(const TfrcFile &tfrc) const;
    bool saveWorlds(TfrcFile *tfrc, const QList<WorldDef> &before, const QList<WorldDef> &worlds);
    void updateEngineWorlds(const QList<WorldDef> &worlds);
    void rebuildDeleteWorldMenu();
    void deleteWorld(const QString &name);

    Engine *m_engine;
    TfStyle m_style;
    InputFormats m_formats;
    Watchfor m_watchfor;
    QList<HighlightRule> m_rules;	// QtFugue's own; the .tfrc's are read when needed
    QString m_tfrcPath;
    QString m_tfrcSaveTo;
    TfrcFile m_tfrcKnown;	// as the running tf knows it, or as saved here
    QFileSystemWatcher *m_watcher = nullptr;	// of the settings and the tfrc
    QTimer *m_reloadTimer = nullptr;
    bool m_reloading = false;
    QString m_language;	// of the dictionary, as in the settings
    QString m_libDir;
    QList<CommandButton> m_buttons;
    QList<QAction *> m_buttonActions;	// one per button
    QToolBar *m_buttonBar = nullptr;
    QAction *m_macroSeparator = nullptr;	// on the bar, before the macros
    QAction *m_editSeparator = nullptr;	// and before Edit Buttons
    QList<CommandMacro> m_macros;
    QList<QAction *> m_macroActions;	// one per macro, checked while it runs
    QMenu *m_macroMenu = nullptr;
    QAction *m_stopMacroAction = nullptr;
    bool m_shellRunning = false;	// tf waits for /sh's command
    QMenu *m_deleteWorldMenu;
    QHash<QString, MacroRun *> m_runs;	// by key(world)
    QTabWidget *m_tabs;
    WorldTab *m_console;
    QHash<QString, WorldTab *> m_worldTabs;	// key: world name, lower case
    QSet<WorldTab *> m_unseen;
    // on a Mac, what the Dock icon does about text that arrives while another
    // program is in use: badge, bounce (and badge), keepBouncing (and badge)
    // or nothing
    QString m_dockNotice;
    QSet<WorldTab *> m_dockTabs;	// those the badge counts
    QStringList m_worlds;			// defined worlds, in definition order
    HelpWindow *m_help = nullptr;	// made when first asked for
    QMenu *m_connectMenu = nullptr;
    SoundPlayer *m_sound;
    QHash<QString, QElapsedTimer> m_soundProblems;	// when each was last told
    SpellChecker *m_spell;	// one for all the tabs
    bool m_spellAsYouType = true;
    QAction *m_spellAsYouTypeAction = nullptr;
    QMenu *m_dictionaryMenu = nullptr;
    QMenu *m_themeMenu = nullptr;
    // tf's status line (status_fields: world, activity, clock...), under the tabs
    QWidget *m_statusArea = nullptr;
    QList<QLabel *> m_statusRows;
    QList<StyledLine> m_statusLines;
    QList<WorldDef> m_ownWorlds;	// QtFugue's (not the .tfrc's)
    QHash<QString, Worlds::Options> m_worldOptions;	// of all worlds, as in the settings
    QHash<QString, Engine::Credentials> m_credentials;	// by lower-case world name
    QStringList m_worldProblems;	// from startup, shown once the window is up
    QTimer *m_resizeTimer;
    QPointer<UpdateDialog> m_update;
    QString m_setup;	// a new release's setup program, to run after closing
    bool m_closing = false;
    bool m_engineDone = false;
};
