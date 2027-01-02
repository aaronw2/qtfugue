// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine/engine.h"
#include "core/paths.h"
#include "core/tfrc.h"
#include "ui/mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QMessageBox>

// Where tf's macro library (stdlib.tf and friends) is: next to the program
// (build tree, Windows), in the app bundle (macOS), or installed under
// share/qtfugue (Linux).
static QString findLibDir(const QString &given)
{
    QStringList candidates;
    if (!given.isEmpty())
        candidates << given;
    const QString app = QCoreApplication::applicationDirPath();
    candidates << app + QStringLiteral("/tf-lib")
               << app + QStringLiteral("/../Resources/tf-lib")
               << app + QStringLiteral("/../share/qtfugue/tf-lib");
    for (const QString &c : std::as_const(candidates))
        if (QFileInfo::exists(c + QStringLiteral("/stdlib.tf")))
            return QDir::cleanPath(QFileInfo(c).absoluteFilePath());
    return QString();
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("QtFugue"));
    QApplication::setOrganizationName(QStringLiteral("QtFugue"));
    QApplication::setApplicationVersion(QStringLiteral(QTFUGUE_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("qtfugue"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/qtfugue-128.png")));
    Paths::migrateSettings();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("TinyFugue with a Qt interface"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption libOpt(QStringList{QStringLiteral("L"), QStringLiteral("libdir")},
                              QStringLiteral("Use <dir> as tf's library directory."),
                              QStringLiteral("dir"));
    QCommandLineOption fileOpt(QStringList{QStringLiteral("f"), QStringLiteral("config")},
                               QStringLiteral("Load <file> instead of QtFugue's tfrc or ~/.tfrc "
                                              "(\"\" for none)."),
                               QStringLiteral("file"));
    QCommandLineOption noConnectOpt(QStringList{QStringLiteral("n"), QStringLiteral("no-connect")},
                                    QStringLiteral("Don't connect to the first world at startup."));
    parser.addOption(libOpt);
    parser.addOption(noConnectOpt);
    parser.addOption(fileOpt);
    parser.process(app);

    const QString libDir = findLibDir(parser.value(libOpt));
    if (libDir.isEmpty()) {
        QMessageBox::critical(nullptr, QStringLiteral("QtFugue"),
                              QStringLiteral("TinyFugue's library (stdlib.tf) wasn't found next to "
                                             "the program. Give its folder with --libdir."));
        return 1;
    }

    Engine engine;
    MainWindow window(&engine);
    window.setLibDir(libDir);
    // The tfrc tf will load: QtFugue's own (in its configuration folder),
    // else ~/.tfrc as terminal tf reads it; the first save from the Worlds
    // or Highlights dialog puts a ~/.tfrc, changed, in QtFugue's folder, and
    // leaves ~/.tfrc to terminal tf.  --config names one to use in place
    // (none with --config "").
    QString config;
    if (!parser.isSet(fileOpt)) {
        config = TfrcFile::defaultPath();
        window.setTfrcPath(config, Paths::tfrc());
    } else {
        config = parser.value(fileOpt);
        if (!config.isEmpty())
            window.setTfrcPath(QFileInfo(config).absoluteFilePath());
    }
    window.show();
    engine.start(libDir, parser.isSet(fileOpt) || !config.isEmpty() ? config : QString(),
                 !parser.isSet(noConnectOpt));
    window.followSettings();
    window.startUpdateChecks();
    return app.exec();
}
