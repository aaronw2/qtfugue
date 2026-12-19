// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The engine thread, and the C functions tf's engine calls (engine/tfqt.h).
//
// tf's main_loop() runs on the engine thread for the whole session.  Where
// the terminal tf would sit in select(), it calls tfq_wait(), which runs a
// QEventLoop on this thread until a socket or the GUI wakes it, or a timer
// runs out.  Socket signals only record what happened and wake the loop; tf
// code itself never runs inside Qt's event dispatch.

#include "engine.h"

#include "core/certificatecheck.h"

#include "attrbits.h"
#include "tfqt.h"
#include "xterm.h"

#include <QAbstractSocket>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QPointer>
#include <QProcess>
#include <QQueue>
#include <QSet>
#include <QSslError>
#include <QSslCipher>
#include <QSslSocket>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThread>
#include <QTimer>

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <atomic>
#include <cstring>
#include <vector>

namespace {

struct Connection {
    QSslSocket *socket = nullptr;
    int state = TFQ_CONNECTING;
    QByteArray error;
    QByteArray cipher;
    quint16 port = 0;
};

struct PendingInput {
    QByteArray world;
    QByteArray line;
    int kind = TFQ_INPUT_TYPED;
};

// Text for a server that is not UTF-8 clean, as Latin-1.  Typographic
// punctuation (which editors and phones put in for you) becomes its ASCII
// form; anything else outside Latin-1, or a C1 control, becomes '?'.
QByteArray toLatin1Text(const QString &text)
{
    QByteArray out;
    out.reserve(text.size());
    for (const char32_t c : text.toUcs4()) {
        switch (c) {
        case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032:
            out += '\'';
            break;
        case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033:
            out += '"';
            break;
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014:
        case 0x2015: case 0x2212:
            out += '-';
            break;
        case 0x2026:
            out += "...";
            break;
        default:
            out += (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) ? char(c) : '?';
            break;
        }
    }
    return out;
}

} // namespace

class EngineWorker : public QObject {
    Q_OBJECT
public:
    explicit EngineWorker(Engine *engine) : m_engine(engine) {}

    // ---- GUI thread side (thread-safe) ----
    void postInput(const QString &world, const QString &line, int kind = TFQ_INPUT_TYPED)
    {
        {
            QMutexLocker lock(&m_inputMutex);
            m_input.enqueue({world.toUtf8(), encode(line), kind});
            m_inputCount = m_input.size();
        }
        QMetaObject::invokeMethod(this, &EngineWorker::wake, Qt::QueuedConnection);
    }

    // What the user types (and QtFugue keeps for them) as the bytes sent:
    // UTF-8, or Latin-1 for servers that mangle UTF-8.  World names are
    // always UTF-8, as tf has them.
    std::atomic<bool> utf8{false};
    QByteArray encode(const QString &text) const
    {
        return utf8 ? text.toUtf8() : toLatin1Text(text);
    }

    // set from the GUI thread, read on the engine thread
    void setCertificateChecks(const QSet<QString> &worlds, const QHash<QString, QString> &trusted)
    {
        QMutexLocker lock(&m_worldMutex);
        m_verify = worlds;
        m_trusted = trusted;
    }
    void setCredentials(const QHash<QString, Engine::Credentials> &c)
    {
        QMutexLocker lock(&m_worldMutex);
        m_credentials = c;
    }
    bool verifies(const QString &world)
    {
        QMutexLocker lock(&m_worldMutex);
        return m_verify.contains(world.toLower());
    }
    QString trustedCertificate(const QString &world)
    {
        QMutexLocker lock(&m_worldMutex);
        return m_trusted.value(world.toLower());
    }
    bool credentials(const QString &world, Engine::Credentials *out)
    {
        QMutexLocker lock(&m_worldMutex);
        auto it = m_credentials.constFind(world.toLower());
        if (it == m_credentials.constEnd())
            return false;
        *out = *it;
        return true;
    }
    QByteArray m_character, m_password;	// for tfq_credentials()
    QByteArray m_shellError;	// for tfq_shell_error()
    std::atomic<bool> quitting{false};

    std::atomic<int> columns{80};
    std::atomic<int> statusColumns{0};
    std::atomic<int> lines{24};
    QByteArray libDir;
    QByteArray configFile;
    bool loadConfig = true;
    bool autoConnect = true;

    // ---- engine thread side ----
public slots:
    void run()
    {
        // tf_main(argc, argv), as if started as: qtfugue -L<libdir> [-f<file>]
        std::vector<QByteArray> args;
        args.push_back("qtfugue");
        args.push_back("-L" + libDir);
        if (!autoConnect)
            args.push_back("-n");
        if (!loadConfig)
            args.push_back("-f" + configFile);
        std::vector<char *> argv;
        for (auto &a : args)
            argv.push_back(a.data());
        argv.push_back(nullptr);
        const int code = tf_main(int(args.size()), argv.data());
        // close anything tf left open
        for (auto &c : m_connections)
            if (c.socket)
                c.socket->abort();
        qDeleteAll(m_sockets);
        emit m_engine->finished(code);
        QThread::currentThread()->quit();
    }

    void wake()
    {
        m_woken = true;
        if (m_loop)
            m_loop->quit();
    }

    void stopShell()
    {
        if (!m_shell)
            return;
        m_shellStopped = true;
#ifdef Q_OS_UNIX
        // the command is a session of its own: end all of it, not only the shell
        if (const qint64 pid = m_shell->processId(); pid > 0)
            ::kill(-pid_t(pid), SIGKILL);
#endif
        m_shell->kill();
    }

public:
    // /sh <command>: its output goes to tf as it comes.  tf waits, as in the
    // terminal, but this thread's events go on, so connections stay alive.
    int shell(const QString &command)
    {
        m_shellError.clear();
        if (m_shell || quitting)
            return -1;
        QProcess p;
        m_shell = &p;
        m_shellStopped = false;
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.setStandardInputFile(QProcess::nullDevice());
#ifdef Q_OS_WIN
        p.setProgram(qEnvironmentVariable("COMSPEC", QStringLiteral("cmd.exe")));
        p.setNativeArguments(QStringLiteral("/s /c \"%1\"").arg(command));
#else
        p.setProgram(QStringLiteral("/bin/sh"));
        p.setArguments({QStringLiteral("-c"), command});
        p.setChildProcessModifier([] {
            ::setsid();
            // "command &" outlives the pipe that its output goes to
            ::signal(SIGPIPE, SIG_IGN);
        });
#endif
        QEventLoop loop;
        bool started = false, ended = false;
        QByteArray pending;
        auto passLines = [&](bool all) {
            pending += p.readAll();
            int from = 0;
            for (int end; (end = pending.indexOf('\n', from)) >= 0; from = end + 1)
                shellLine(pending.mid(from, end - from));
            pending.remove(0, from);
            if (!pending.isEmpty() && (all || pending.size() > 65536)) {
                shellLine(pending);
                pending.clear();
            }
        };
        QObject::connect(&p, &QProcess::started, &loop, [&] { started = true; });
        QObject::connect(&p, &QProcess::readyRead, &loop, &QEventLoop::quit);
        QObject::connect(&p, &QProcess::finished, &loop, [&] { ended = true; loop.quit(); });
        QObject::connect(&p, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) {
                ended = true;
                loop.quit();
            }
        });
        emit m_engine->shellRunning(true);
        p.start();
        // tf's code (shellLine) runs here, never inside Qt's event dispatch
        while (!ended) {
            loop.exec();
            passLines(false);
        }
        passLines(true);
        m_shell = nullptr;
        emit m_engine->shellRunning(false);
        if (m_shellStopped) {
            m_shellError = "stopped";
            return -1;
        }
        if (!started) {
            m_shellError = p.errorString().toLocal8Bit();
            return -1;
        }
        return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
    }

    // /sh alone: a terminal window, on its own.
    int terminal(const QString &shell)
    {
        m_shellError.clear();
        QProcess p;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        if (!shell.isEmpty())
            env.insert(QStringLiteral("SHELL"), shell);
        p.setProcessEnvironment(env);
#if defined(Q_OS_WIN)
        // Qt gives a console program started this way a window of its own
        p.setProgram(shell.isEmpty() ? qEnvironmentVariable("COMSPEC", QStringLiteral("cmd.exe"))
                                     : shell);
        if (p.startDetached())
            return 0;
        m_shellError = p.errorString().toLocal8Bit();
        return -1;
#elif defined(Q_OS_MACOS)
        p.setProgram(QStringLiteral("/usr/bin/open"));
        p.setArguments({QStringLiteral("-a"), QStringLiteral("Terminal"), QDir::currentPath()});
        if (p.startDetached())
            return 0;
        m_shellError = p.errorString().toLocal8Bit();
        return -1;
#else
        // the user's choice, then the desktop's own, then any
        QStringList names{qEnvironmentVariable("TERMINAL"), QStringLiteral("xdg-terminal-exec")};
        const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        if (desktop.contains(QLatin1String("kde")))
            names << QStringLiteral("konsole");
        if (desktop.contains(QLatin1String("gnome")))
            names << QStringLiteral("kgx") << QStringLiteral("gnome-terminal");
        for (const char *n : {"x-terminal-emulator", "konsole", "gnome-terminal", "kgx",
                              "xfce4-terminal", "mate-terminal", "lxterminal", "foot", "kitty",
                              "alacritty", "xterm"})
            names << QLatin1String(n);
        for (const QString &n : std::as_const(names)) {
            const QString path = n.isEmpty() ? QString() : QStandardPaths::findExecutable(n);
            if (path.isEmpty())
                continue;
            p.setProgram(path);
            if (p.startDetached())
                return 0;
        }
        m_shellError = "no terminal program found; set TERMINAL in the environment to yours";
        return -1;
#endif
    }

    int wait(long timeoutUs)
    {
        m_woken = false;
        if (timeoutUs == 0) {
            QCoreApplication::processEvents(QEventLoop::AllEvents);
            return m_woken ? 1 : 0;
        }
        // Something may have arrived while tf was busy: don't sleep on it.
        QCoreApplication::processEvents(QEventLoop::AllEvents);
        if (m_woken || hasInput())
            return 1;

        QEventLoop loop;
        QTimer timer;
        if (timeoutUs > 0) {
            timer.setSingleShot(true);
            timer.setTimerType(Qt::PreciseTimer);
            QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
            timer.start(int((timeoutUs + 999) / 1000));
        }
        m_loop = &loop;
        loop.exec();
        m_loop = nullptr;
        return m_woken ? 1 : 0;
    }

    static void shellLine(QByteArray line)
    {
        if (line.endsWith('\r'))
            line.chop(1);
        line.replace('\0', "");
        tfq_shell_line(line.constData());
    }

    bool hasInput()
    {
        QMutexLocker lock(&m_inputMutex);
        return !m_input.isEmpty();
    }

    bool nextInput(const char **world, const char **line, int *kind)
    {
        QMutexLocker lock(&m_inputMutex);
        if (m_input.isEmpty())
            return false;
        m_current = m_input.dequeue();
        m_inputCount = m_input.size();
        *world = m_current.world.constData();
        *line = m_current.line.constData();
        *kind = m_current.kind;
        return true;
    }

    int open(const char *host, const char *port, bool ssl, const QString &world)
    {
        bool ok = false;
        int portNum = QByteArray(port).toInt(&ok);
        if (!ok) {
            // tf allows service names; the common one is enough here
            if (qstrcmp(port, "telnet") == 0) {
                portNum = 23;
                ok = true;
            }
        }
        if (!ok || portNum <= 0 || portNum > 65535) {
            m_lastError = QByteArray("unknown port: ") + port;
            return -1;
        }
        if (ssl && !QSslSocket::supportsSsl()) {
            m_lastError = "SSL is not available in this Qt installation";
            return -1;
        }

        const int id = m_nextId++;
        auto *socket = new QSslSocket(this);
        m_sockets.insert(id, socket);
        Connection &c = m_connections[id];
        c.socket = socket;
        c.port = quint16(portNum);

        auto setConnected = [this, id] {
            auto it = m_connections.find(id);
            if (it == m_connections.end() || it->state != TFQ_CONNECTING)
                return;
#ifdef Q_OS_MACOS
            // Qt can take a connection the server refused for one it made:
            // then there is nobody at the other end
            sockaddr_storage peer;
            socklen_t size = sizeof peer;
            if (::getpeername(int(it->socket->socketDescriptor()),
                              reinterpret_cast<sockaddr *>(&peer), &size) < 0) {
                it->state = TFQ_FAILED;
                it->error = "Connection refused";
                wake();
                return;
            }
#endif
            it->state = TFQ_CONNECTED;
            if (it->socket->isEncrypted())
                it->cipher = it->socket->sessionCipher().name().toUtf8();
            wake();
        };
        if (ssl) {
            connect(socket, &QSslSocket::encrypted, this, setConnected);
            if (verifies(world)) {
                // a certificate that isn't valid for the host ends the
                // handshake; say why, rather than Qt's general message
                connect(socket, &QSslSocket::sslErrors, this,
                        [this, id, trusted = trustedCertificate(world)](const QList<QSslError> &errors) {
                            auto it = m_connections.find(id);
                            if (it == m_connections.end())
                                return;
                            if (!trusted.isEmpty()) {
                                if (CertificateCheck::fingerprint(it->socket->peerCertificate()) == trusted) {
                                    it->socket->ignoreSslErrors();
                                    return;
                                }
                                it->error = "the server's certificate isn't the one you trusted: if the "
                                            "server has a new one, check it in Options > Worlds";
                                return;
                            }
                            QStringList why;
                            for (const QSslError &e : errors)
                                why << e.errorString();
                            it->error = ("the server's certificate isn't trusted: "
                                         + why.join(QStringLiteral("; ")))
                                            .toUtf8();
                        });
            } else {
                // tf's OpenSSL build never verified certificates, and many
                // MUDs use self-signed ones: unless the world asks for it
                connect(socket, &QSslSocket::sslErrors, socket,
                        [socket](const QList<QSslError> &) { socket->ignoreSslErrors(); });
            }
        } else {
            connect(socket, &QAbstractSocket::connected, this, setConnected);
        }
        connect(socket, &QIODevice::readyRead, this, &EngineWorker::wake);
        connect(socket, &QAbstractSocket::errorOccurred, this,
                [this, id](QAbstractSocket::SocketError err) {
                    auto it = m_connections.find(id);
                    if (it == m_connections.end())
                        return;
                    if (it->state == TFQ_CONNECTING) {
                        it->state = TFQ_FAILED;
                        if (it->error.isEmpty())	// not already the certificate's
                            it->error = it->socket->errorString().toUtf8();
                    } else if (it->state == TFQ_CONNECTED) {
                        it->state = TFQ_CLOSED;
                        // a peer closing is an ordinary end, not an error
                        if (err != QAbstractSocket::RemoteHostClosedError)
                            it->error = it->socket->errorString().toUtf8();
                    }
                    wake();
                });
        connect(socket, &QAbstractSocket::disconnected, this, [this, id] {
            auto it = m_connections.find(id);
            if (it != m_connections.end() && it->state == TFQ_CONNECTED) {
                it->state = TFQ_CLOSED;
                wake();
            }
        });

        if (ssl)
            socket->connectToHostEncrypted(QString::fromUtf8(host), c.port);
        else
            socket->connectToHost(QString::fromUtf8(host), c.port);
        return id;
    }

    void close(int id)
    {
        if (QSslSocket *s = m_sockets.take(id)) {
            s->disconnect(this);
            s->abort();
            s->deleteLater();
        }
        m_connections.remove(id);
    }

    Connection *conn(int id)
    {
        auto it = m_connections.find(id);
        return it == m_connections.end() ? nullptr : &*it;
    }

    QByteArray m_lastError;
    QByteArray m_scratch;
    Engine *m_engine;

private:
    QMutex m_worldMutex;
    QSet<QString> m_verify;
    QHash<QString, QString> m_trusted;	// certificates, by lower-case world name
    QHash<QString, Engine::Credentials> m_credentials;
    QMutex m_inputMutex;
    QQueue<PendingInput> m_input;
    PendingInput m_current;
    std::atomic<int> m_inputCount{0};
    QProcess *m_shell = nullptr;	// /sh's command
    bool m_shellStopped = false;
    QHash<int, Connection> m_connections;
    QHash<int, QSslSocket *> m_sockets;
    int m_nextId = 0;
    QEventLoop *m_loop = nullptr;
    bool m_woken = false;
};

// The one worker; tf's engine is a singleton anyway.
static EngineWorker *g_worker = nullptr;

// ---------------------------------------------------------------------------
// Engine (GUI thread)

Engine::Engine(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<StyledLine>();
    qRegisterMetaType<Engine::WorldEvent>();
    Q_ASSERT(!g_worker);
    m_worker = new EngineWorker(this);
    g_worker = m_worker;
    m_thread = new QThread(this);
    m_thread->setObjectName(QStringLiteral("tf engine"));
    m_worker->moveToThread(m_thread);
    connect(m_thread, &QThread::started, m_worker, &EngineWorker::run);
}

Engine::~Engine()
{
    if (m_thread->isRunning()) {
        quit();
        if (!m_thread->wait(3000)) {
            // tf is stuck (e.g. in a long macro): don't hang the exit
            m_thread->terminate();
            m_thread->wait(1000);
        }
    }
    delete m_worker;
    g_worker = nullptr;
}

void Engine::start(const QString &libDir, const QString &configFile, bool autoConnect)
{
    m_worker->autoConnect = autoConnect;
    m_worker->libDir = libDir.toLocal8Bit();
    m_worker->loadConfig = configFile.isNull();
    m_worker->configFile = configFile.toLocal8Bit();
    m_thread->start();
}

bool Engine::isRunning() const
{
    return m_thread->isRunning();
}

void Engine::sendLine(const QString &world, const QString &line)
{
    m_worker->postInput(world, line);
}

void Engine::runCommand(const QString &line)
{
    m_worker->postInput(QString(), line, TFQ_INPUT_COMMAND);
}

void Engine::setForeground(const QString &world)
{
    m_worker->postInput(world, QString(), TFQ_INPUT_FOREGROUND);
}

void Engine::setScreenSize(int columns, int lines, int statusColumns)
{
    if (columns > 0)
        m_worker->columns = columns;
    if (lines > 0)
        m_worker->lines = lines;
    if (statusColumns > 0)
        m_worker->statusColumns = statusColumns;
    // tf takes the new size on its next pass
    QMetaObject::invokeMethod(m_worker, &EngineWorker::wake, Qt::QueuedConnection);
}

void Engine::setUtf8(bool on)
{
    m_worker->utf8 = on;
}

bool Engine::utf8() const
{
    return m_worker->utf8;
}

void Engine::setCertificateChecks(const QSet<QString> &worlds, const QHash<QString, QString> &trusted)
{
    QHash<QString, QString> lowerTrusted;
    for (auto it = trusted.constBegin(); it != trusted.constEnd(); ++it)
        lowerTrusted.insert(it.key().toLower(), it.value());
    QSet<QString> lower;
    for (const QString &w : worlds)
        lower.insert(w.toLower());
    m_worker->setCertificateChecks(lower, lowerTrusted);
}

void Engine::setCredentials(const QHash<QString, Credentials> &credentials)
{
    QHash<QString, Credentials> lower;
    for (auto it = credentials.constBegin(); it != credentials.constEnd(); ++it)
        lower.insert(it.key().toLower(), it.value());
    m_worker->setCredentials(lower);
}

void Engine::stopShell()
{
    QMetaObject::invokeMethod(m_worker, &EngineWorker::stopShell, Qt::QueuedConnection);
}

void Engine::quit()
{
    m_worker->quitting = true;
    stopShell();
    sendLine(QString(), QStringLiteral("/quit -y"));
}

// ---------------------------------------------------------------------------
// The C interface tf's engine calls (engine thread only)

// A 24-bit colour's number in the engine's table, renumbered into the
// line's own colours (StyledLine::colors), so the line stands alone.
static quint64 lineColors(quint64 a, StyledLine &l, QHash<int, int> &seen)
{
    auto renumber = [&](int color) {
        auto it = seen.constFind(color);
        if (it != seen.constEnd())
            return *it;
        const int local = 256 + int(l.colors.size());
        l.colors.append(QRgb(0xff000000u | xterm_color_rgb(color)));
        seen.insert(color, local);
        return local;
    };
    if ((a & F_FGCOLOR) && attr2fgcolor(a) >= 256)
        a = (a & ~F_FGCOLORMASK) | fgcolor2attr(renumber(attr2fgcolor(a)));
    if ((a & F_BGCOLOR) && attr2bgcolor(a) >= 256)
        a = (a & ~F_BGCOLORMASK) | bgcolor2attr(renumber(attr2bgcolor(a)));
    return a;
}

static StyledLine makeLine(const char *text, int len, const uint64_t *attrs, uint64_t lineattr)
{
    StyledLine l;
    QHash<int, int> seen;
    l.text = QByteArray(text, len);
    l.lineAttr = lineColors(lineattr, l, seen);
    if (attrs) {
        l.attrs.resize(len);
        for (int i = 0; i < len; ++i)
            l.attrs[i] = lineColors(attrs[i], l, seen);
    }
    return l;
}

extern "C" {

int tfq_open(const char *host, const char *port, int ssl, const char *world,
             const char *)
{
    return g_worker->open(host, port, ssl != 0, QString::fromUtf8(world ? world : ""));
}

int tfq_credentials(const char *world, const char **character, const char **pass)
{
    Engine::Credentials c;
    if (!world || !g_worker->credentials(QString::fromUtf8(world), &c))
        return 0;
    g_worker->m_character = g_worker->encode(c.character);
    g_worker->m_password = g_worker->encode(c.password);
    *character = g_worker->m_character.constData();
    *pass = g_worker->m_password.constData();
    return 1;
}

void tfq_close(int id)
{
    g_worker->close(id);
}

int tfq_conn_state(int id)
{
    Connection *c = g_worker->conn(id);
    return c ? c->state : TFQ_CLOSED;
}

const char *tfq_conn_error(int id)
{
    if (id < 0)
        g_worker->m_scratch = g_worker->m_lastError;
    else if (Connection *c = g_worker->conn(id))
        g_worker->m_scratch = c->error;
    else
        g_worker->m_scratch.clear();
    return g_worker->m_scratch.constData();
}

const char *tfq_conn_cipher(int id)
{
    Connection *c = g_worker->conn(id);
    if (!c || c->cipher.isEmpty())
        return nullptr;
    return c->cipher.constData();
}

int tfq_bytes_available(int id)
{
    Connection *c = g_worker->conn(id);
    if (!c || !c->socket)
        return 0;
    const qint64 n = c->socket->bytesAvailable();
    return n > 0x7fffffff ? 0x7fffffff : int(n);
}

int tfq_read(int id, char *buf, int size)
{
    Connection *c = g_worker->conn(id);
    if (!c || !c->socket)
        return 0;
    const qint64 n = c->socket->read(buf, size);
    return n > 0 ? int(n) : 0;
}

int tfq_write(int id, const char *buf, int len)
{
    Connection *c = g_worker->conn(id);
    if (!c || !c->socket || c->state != TFQ_CONNECTED)
        return -1;
    const qint64 n = c->socket->write(buf, len);
    return n < 0 ? -1 : int(n);
}

const char *tfq_conn_address(int id)
{
    Connection *c = g_worker->conn(id);
    if (!c || !c->socket)
        return "";
    g_worker->m_scratch = c->socket->peerAddress().toString().toLatin1();
    return g_worker->m_scratch.constData();
}

int tfq_conn_port(int id)
{
    Connection *c = g_worker->conn(id);
    return c ? c->port : 0;
}

void tfq_set_keepalive(int id, int on)
{
    Connection *c = g_worker->conn(id);
    if (c && c->socket)
        c->socket->setSocketOption(QAbstractSocket::KeepAliveOption, on ? 1 : 0);
}

int tfq_play(const char *name, int volume)
{
    emit g_worker->m_engine->playSound(QString::fromUtf8(name), volume);
    return 1;	// the window says so if there's no such file
}

void tfq_stop_sounds(void)
{
    emit g_worker->m_engine->stopSounds();
}

int tfq_shell(const char *cmd)
{
    return g_worker->shell(QString::fromLocal8Bit(cmd));
}

int tfq_terminal(const char *shell)
{
    return g_worker->terminal(QString::fromLocal8Bit(shell ? shell : ""));
}

const char *tfq_shell_error(void)
{
    return g_worker->m_shellError.constData();
}

int tfq_wait(long timeout_us)
{
    return g_worker->wait(timeout_us);
}

int tfq_next_input(const char **world, const char **line, int *kind)
{
    return g_worker->nextInput(world, line, kind) ? 1 : 0;
}

int tfq_input_pending(void)
{
    return g_worker->hasInput() ? 1 : 0;
}

void tfq_line(const char *world, const char *text, int len, const uint64_t *attrs,
              uint64_t lineattr)
{
    emit g_worker->m_engine->lineReceived(QString::fromUtf8(world),
                                          makeLine(text, len, attrs, lineattr));
}

void tfq_prompt(const char *world, const char *text, int len, const uint64_t *attrs,
                uint64_t lineattr)
{
    emit g_worker->m_engine->promptChanged(QString::fromUtf8(world),
                                           makeLine(text, len, attrs, lineattr));
}

void tfq_status(int row, int rows, const char *text, int len, const uint64_t *attrs)
{
    emit g_worker->m_engine->statusChanged(row, rows, makeLine(text, len, attrs, 0));
}

void tfq_bell(void)
{
    emit g_worker->m_engine->bell();
}

void tfq_world_event(const char *world, int event)
{
    emit g_worker->m_engine->worldEvent(QString::fromUtf8(world),
                                        static_cast<Engine::WorldEvent>(event));
}

int tfq_columns(void)
{
    return g_worker->columns;
}

long tfq_pid(void)
{
    return long(QCoreApplication::applicationPid());
}

int tfq_utf8(void)
{
    return g_worker->utf8;
}

void tfq_hostname(char *buf, int size)
{
    if (size <= 0)
        return;
    const QByteArray name = QSysInfo::machineHostName().toLocal8Bit();
    const int n = qMin(int(name.size()), size - 1);
    memcpy(buf, name.constData(), size_t(n));
    buf[n] = '\0';
}

int tfq_lines(void)
{
    return g_worker->lines;
}

int tfq_status_columns(void)
{
    return g_worker->statusColumns;
}

} // extern "C"

#include "engine.moc"
