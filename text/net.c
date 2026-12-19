/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* The terminal program's connections: the functions of engine/tfqt.h for
 * opening, reading and writing them, and for waiting.  (In QtFugue, Qt does
 * this: src/engine/engine.cpp.)
 *
 * Names are looked up by a child process, and connecting and SSL's handshake
 * don't block, so tf never waits for a server.  Data that can't be sent yet
 * is queued. */

#include "tfconfig.h"
#include <sys/types.h>
#include <poll.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/uio.h>	/* the resolver child uses writev() */
#include <sys/wait.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <signal.h>	/* for killing resolver child process */
#if HAVE_SSL
# include <openssl/ssl.h>
# include <openssl/err.h>
#endif
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "world.h"
#include "socket.h"
#include "macro.h"	/* do_hook() */
#include "output.h"	/* oflush() */
#include "signals.h"	/* interrupted() */
#include "variable.h"
#include "tfqt.h"

#define CONN_WAIT 400	/* ms to wait for a new connection, so that a fast
			 * one looks immediate */

/* The standard message for EAI_SERVICE is horrible.  We override it. */
#define gai_strerror(err) \
    ((err) == EAI_SERVICE ? "unknown service (port) name" : (gai_strerror)(err))

typedef enum {
    RESOLVING,		/* fd is the resolver child's pipe */
    CONNECTING,		/* waiting for connect() */
    HANDSHAKE,		/* waiting for SSL_connect() */
    OPEN,
    DONE		/* failed or closed */
} phase_t;

typedef struct Conn {
    phase_t phase;
    int state;			/* enum tfq_state */
    int dead;			/* tfq_close() was called */
    int fd;
    pid_t pid;			/* resolver child, or -1 */
    char *world, *host, *port;
    struct addrinfo *addrs;	/* possible server addresses */
    struct addrinfo *addr;	/* the one in use */
    int own_addrs;		/* addrs is from unpack_addrinfo() */
    struct addrinfo *myaddr;	/* explicit client address */
    char *error;
    char in[16 * 1024];		/* received, not yet read by the engine */
    int inpos, inlen;
    char *out;			/* not yet sent */
    size_t outlen, outsize;
#if HAVE_SSL
    int use_ssl;
    SSL *ssl;
    short ssl_want;		/* POLLIN or POLLOUT, when it must wait */
#endif
} Conn;

typedef struct {
    int err;
    size_t size;
} nbgai_hdr_t;

static Conn **conns = NULL;	/* a connection's id is its index */
static int nconns = 0;
static int busy = 0;		/* depth of calls using a Conn */
static char *open_error = NULL;	/* why tfq_open() returned -1 */
static int *watched = NULL;	/* other descriptors to wait for: /quote ! */
static int nwatched = 0, watched_size = 0;
static int watch_input = 1;	/* is the keyboard not at EOF? */
static int input_ready = 0;

#if HAVE_SSL
static SSL_CTX *ssl_ctx = NULL;
#endif
#if HAVE_SSL
const int feature_ssl = 1;
#else
const int feature_ssl = 0;
#endif

static void start_connect(Conn *c);

static void set_error(char **where, const char *what, const char *why)
{
    char buf[1200];
    if (what && *what) snprintf(buf, sizeof(buf), "%.600s: %.500s", what, why);
    else snprintf(buf, sizeof(buf), "%s", why);
    if (*where) FREE(*where);
    *where = STRDUP(buf);
}

static Conn *conn(int id)
{
    return (id >= 0 && id < nconns && conns[id] && !conns[id]->dead) ?
	conns[id] : NULL;
}

/* A numeric address.  port may be NULL. */
static const char *ai_host(const struct addrinfo *ai, int *port)
{
    static char host[NI_MAXHOST];
    char serv[NI_MAXSERV];

    if (port) *port = 0;
    if (getnameinfo(ai->ai_addr, ai->ai_addrlen, host, sizeof(host),
	serv, sizeof(serv), NI_NUMERICHOST | NI_NUMERICSERV) != 0)
	    return "?";
    if (port) *port = atoi(serv);
    return host;
}

static const char *printai(const struct addrinfo *ai)
{
    static char buf[NI_MAXHOST + 16];
    int port;
    const char *host = ai_host(ai, &port);
    snprintf(buf, sizeof(buf), "%s %d", host, port);
    return buf;
}

/* The hooks run with the connection's own world current. */
#define conn_hook(c, args) \
    do { \
	struct Sock *saved_xsock = xsock; \
	World *w = find_world((c)->world); \
	if (w && w->sock) xsock = w->sock; \
	do_hook args; \
	oflush(); \
	xsock = saved_xsock; \
    } while (0)

static void close_fd(Conn *c)
{
#if HAVE_SSL
    if (c->ssl) {
	SSL_free(c->ssl);
	c->ssl = NULL;
    }
#endif
    if (c->fd >= 0) close(c->fd);
    c->fd = -1;
}

static void end_resolver(Conn *c, int stop)
{
    if (c->pid < 0) return;
    if (stop) kill(c->pid, SIGTERM);
    while (waitpid(c->pid, NULL, 0) < 0 && errno == EINTR) ;
    c->pid = -1;
}

static void free_conn(Conn *c)
{
    close_fd(c);
    end_resolver(c, TRUE);
    if (c->addrs) {
	if (c->own_addrs) FREE(c->addrs);
	else freeaddrinfo(c->addrs);
    }
    if (c->myaddr) freeaddrinfo(c->myaddr);
    if (c->error) FREE(c->error);
    if (c->out) FREE(c->out);
    FREE(c->world);
    FREE(c->host);
    FREE(c->port);
    FREE(c);
}

static void free_dead_conns(void)
{
    int i;
    if (busy) return;
    for (i = 0; i < nconns; i++) {
	if (conns[i] && conns[i]->dead) {
	    free_conn(conns[i]);
	    conns[i] = NULL;
	}
    }
}

/* The connection can't be used any more.  why is NULL if the server closed
 * it. */
static void conn_closed(Conn *c, const char *what, const char *why)
{
    if (c->phase == DONE) return;
    c->phase = DONE;
    c->state = TFQ_CLOSED;
    if (why) set_error(&c->error, what, why);
    close_fd(c);
}

static void conn_failed(Conn *c, const char *what, const char *why)
{
    c->phase = DONE;
    c->state = TFQ_FAILED;
    set_error(&c->error, what, why);
    close_fd(c);
}

/* If there are more addresses to try, hook ICONFAIL and try the next;
 * otherwise, give up (the engine hooks CONFAIL). */
static void addr_failed(Conn *c, const char *what, const char *why)
{
    struct addrinfo *ai, *next = c->addr;
    char wbuf[NI_MAXHOST + 16], ybuf[512];

    /* they may be in buffers that the hook uses */
    snprintf(wbuf, sizeof(wbuf), "%s", what);
    snprintf(ybuf, sizeof(ybuf), "%s", why);
    close_fd(c);
    do {
	next = next->ai_next;
	/* skip an address that is a duplicate of one we've already done */
	for (ai = c->addrs; next && ai != next; ai = ai->ai_next)
	    if (ai->ai_addrlen == next->ai_addrlen &&
		memcmp(ai->ai_addr, next->ai_addr, ai->ai_addrlen) == 0)
		    break;
    } while (next && ai != next);

    if (!next) {
	/* PENDING has already told the address, and CONFAIL names the host */
	conn_failed(c, strcmp(wbuf, printai(c->addr)) == 0 ? NULL : wbuf, ybuf);
	return;
    }
    c->addr = next;
    conn_hook(c, (H_ICONFAIL,
	"%% Intermediate connection to %s failed: %s: %s", "%s %s: %s",
	c->world, wbuf, ybuf));
    if (!c->dead) start_connect(c);
}

#if HAVE_SSL
/* the first error is the cause; the rest are consequences */
static const char *ssl_why(void)
{
    static char buf[256];
    unsigned long e = ERR_get_error();
    if (!e) return errno ? strerror(errno) : "connection closed";
    ERR_error_string_n(e, buf, sizeof(buf));
    ERR_clear_error();
    return buf;
}

static int init_ssl(void)
{
    /* OpenSSL 1.1 and later initialize themselves and seed their own
     * PRNG.  Use OpenSSL's default protocol versions and ciphers. */
    if (ssl_ctx) return 1;
    if (!(ssl_ctx = SSL_CTX_new(TLS_client_method()))) return 0;
#ifdef SSL_OP_IGNORE_UNEXPECTED_EOF
    /* Most servers close without a TLS close_notify.  OpenSSL 1.x reported
     * that as a plain EOF, and tf treats it as one; OpenSSL 3 calls it an
     * error unless told otherwise. */
    SSL_CTX_set_options(ssl_ctx, SSL_OP_IGNORE_UNEXPECTED_EOF);
#endif
    /* the output queue may move between tries */
    SSL_CTX_set_mode(ssl_ctx, SSL_MODE_ENABLE_PARTIAL_WRITE |
	SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
    return 1;
}

/* Is host a numeric IPv4 or IPv6 address?  (SNI must not be one.) */
static int is_numeric_host(const char *host)
{
    struct in_addr a4;
    struct in6_addr a6;
    return inet_pton(AF_INET, host, &a4) == 1 ||
	inet_pton(AF_INET6, host, &a6) == 1;
}

/* After an SSL function returned ret <= 0: 1 if it must wait, 0 at EOF, -1
 * for an error. */
static int ssl_waits(Conn *c, int ret)
{
    switch (SSL_get_error(c->ssl, ret)) {
    case SSL_ERROR_WANT_READ:   c->ssl_want = POLLIN;  return 1;
    case SSL_ERROR_WANT_WRITE:  c->ssl_want = POLLOUT; return 1;
    case SSL_ERROR_ZERO_RETURN: return 0;
    case SSL_ERROR_SYSCALL:
	return (ret == 0 && ERR_peek_error() == 0) ? 0 : -1;
    default: return -1;
    }
}

static void handshake(Conn *c)
{
    int ret;

    errno = 0;
    ERR_clear_error();
    if ((ret = SSL_connect(c->ssl)) == 1) {
	c->phase = OPEN;
	c->state = TFQ_CONNECTED;
	c->ssl_want = 0;
    } else if (ssl_waits(c, ret) <= 0) {
	char why[300];
	snprintf(why, sizeof(why), "SSL: %s", ssl_why());
	addr_failed(c, printai(c->addr), why);
    }
}
#endif

/* connect() has worked */
static void connected(Conn *c)
{
#if HAVE_SSL
    if (c->use_ssl) {
	if (!(c->ssl = SSL_new(ssl_ctx)) || SSL_set_fd(c->ssl, c->fd) <= 0) {
	    conn_failed(c, "SSL", ssl_why());
	    return;
	}
	/* Send the host name (SNI), which servers sharing an address need */
	if (!is_numeric_host(c->host))
	    SSL_set_tlsext_host_name(c->ssl, c->host);
	c->phase = HANDSHAKE;
	handshake(c);
	return;
    }
#endif
    c->phase = OPEN;
    c->state = TFQ_CONNECTED;
}

static void start_connect(Conn *c)
{
    int flags;

    conn_hook(c, (H_PENDING, "%% Trying to connect to %s: %s.", "%s %s",
	c->world, printai(c->addr)));
    if (c->dead) return;
    c->fd = socket(c->addr->ai_family, c->addr->ai_socktype,
	c->addr->ai_protocol);
    if (c->fd < 0) {
	if (errno == EPROTONOSUPPORT || errno == EAFNOSUPPORT)
	    addr_failed(c, "socket", strerror(errno));
	else
	    conn_failed(c, "socket", strerror(errno));
	return;
    }
    fcntl(c->fd, F_SETFD, FD_CLOEXEC);	/* not for /sh and /quote ! */
    if (c->myaddr && bind(c->fd, c->myaddr->ai_addr, c->myaddr->ai_addrlen) < 0)
    {
	addr_failed(c, printai(c->myaddr), strerror(errno));
	return;
    }
    if ((flags = fcntl(c->fd, F_GETFL, 0)) < 0 ||
	fcntl(c->fd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
	conn_failed(c, "fcntl", strerror(errno));
	return;
    }
    c->phase = CONNECTING;
    if (connect(c->fd, c->addr->ai_addr, c->addr->ai_addrlen) == 0)
	connected(c);
    else if (errno != EINPROGRESS && errno != EINTR)
	addr_failed(c, printai(c->addr), strerror(errno));
}

/* The resolver child sends each struct addrinfo followed by its address
 * (see waitforhostname()).  Its pointers are meaningless here, and the
 * records aren't aligned, so copy them into a new list, allocated in one
 * chunk for tffreeaddrinfo().  Returns NULL if there are none. */
static struct addrinfo *unpack_addrinfo(const char *raw, size_t size)
{
    struct rec {
	struct addrinfo ai;
	struct sockaddr_storage addr;
    } *recs;
    struct addrinfo ai;
    size_t off, n = 0, i;

    /* count the complete records */
    for (off = 0; size - off >= sizeof(ai); n++) {
	memcpy(&ai, raw + off, sizeof(ai));
	if (ai.ai_addrlen > sizeof(struct sockaddr_storage) ||
	    ai.ai_addrlen > size - off - sizeof(ai))
	    break;
	off += sizeof(ai) + ai.ai_addrlen;
	if (!ai.ai_next) { n++; break; }
    }
    if (n == 0) return NULL;

    recs = XMALLOC(n * sizeof(*recs));
    for (off = 0, i = 0; i < n; i++) {
	memcpy(&recs[i].ai, raw + off, sizeof(ai));
	off += sizeof(ai);
	memcpy(&recs[i].addr, raw + off, recs[i].ai.ai_addrlen);
	off += recs[i].ai.ai_addrlen;
	recs[i].ai.ai_addr = (struct sockaddr*)&recs[i].addr;
	recs[i].ai.ai_canonname = NULL;
	recs[i].ai.ai_next = (i + 1 < n) ? &recs[i+1].ai : NULL;
    }
    return &recs[0].ai;
}

/* read exactly len bytes from fd, unless an error or EOF comes first */
static int read_all(int fd, void *buf, size_t len)
{
    char *p = buf;
    ssize_t n;
    while (len > 0) {
	n = read(fd, p, len);
	if (n < 0 && errno == EINTR) continue;
	if (n == 0) errno = 0;	/* EOF */
	if (n <= 0) return -1;
	p += n;
	len -= n;
    }
    return 0;
}

static void waitforhostname(int fd, const char *name, const char *port)
{
    /* Uses writev() so the write is atomic, to avoid race condition between
     * writer and reader processes.  (Really, the reader should loop reading
     * until EOF.)
     */
    struct addrinfo *res, *ai;
    struct addrinfo hints;
    nbgai_hdr_t hdr;
#define NIOV 1+2*16
    struct iovec iov[NIOV];
    int niov;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = PF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    hdr.err = getaddrinfo(name, port, &hints, &res);

    if (!hdr.err) {
	hdr.size = 0;
	iov[0].iov_base = (char*)&hdr;
	iov[0].iov_len = sizeof(hdr);
	niov = 1;
	for (ai = res; ai && niov < NIOV; ai = ai->ai_next) {
	    hdr.size += sizeof(*ai) + ai->ai_addrlen;
	    iov[niov].iov_base = (char*)ai;
	    iov[niov].iov_len = sizeof(*ai);
	    niov++;
	    iov[niov].iov_base = (char*)ai->ai_addr;
	    iov[niov].iov_len = ai->ai_addrlen;
	    niov++;
	}
	(void)!writev(fd, iov, niov);
	if (res) freeaddrinfo(res);
    } else {
	hdr.size = 0;
	(void)!write(fd, &hdr, sizeof(hdr));
    }
    close(fd);
}

static int nonblocking_gethost(const char *name, const char *port,
    struct addrinfo **res, pid_t *pidp, const char **what)
{
    int fds[2];
    int err;

    *what = "pipe";
    if (pipe(fds) < 0) return -1;
    *what = "fork";
    *pidp = fork();
    if (*pidp > 0) {          /* parent */
	close(fds[1]);
	return fds[0];
    } else if (*pidp == 0) {  /* child */
	close(fds[0]);
	waitforhostname(fds[1], name, port);
	/* _exit(), not exit(): the child mustn't flush tf's stdio buffers
	 * or run its atexit() functions */
	_exit(0);
    }

    /* failed */
    err = errno;
    close(fds[0]);
    close(fds[1]);
    errno = err;
    return -1;
}

/* The resolver child has answered. */
static void resolved(Conn *c)
{
    nbgai_hdr_t info = { 0, 0 };

    if (read_all(c->fd, &info, sizeof(info)) < 0 || info.err != 0) {
	char why[256];
	snprintf(why, sizeof(why), "%s", info.err ? gai_strerror(info.err) :
	    errno ? strerror(errno) : "resolver exited early");
	end_resolver(c, FALSE);
	conn_failed(c, NULL, why);
	return;
    }
    if (info.size >= sizeof(struct addrinfo) && info.size < 0x10000) {
	char *raw = XMALLOC(info.size);
	if (read_all(c->fd, raw, info.size) == 0)
	    c->addrs = unpack_addrinfo(raw, info.size);
	c->own_addrs = 1;
	FREE(raw);
    }
    close_fd(c);
    end_resolver(c, FALSE);
    if (!(c->addr = c->addrs)) {
	conn_failed(c, NULL, "no usable addresses");
	return;
    }
    start_connect(c);
}

/* Send what is queued, as far as the server takes it now. */
static void flush_out(Conn *c)
{
    size_t done = 0;

    while (c->phase == OPEN && done < c->outlen) {
	ssize_t n;
#if HAVE_SSL
	if (c->ssl) {
	    size_t len = c->outlen - done;
	    errno = 0;
	    ERR_clear_error();
	    n = SSL_write(c->ssl, c->out + done, len > INT_MAX ? INT_MAX :
		(int)len);
	    if (n <= 0) {
		if (ssl_waits(c, (int)n) > 0) break;
		conn_closed(c, "SSL", ssl_why());
		break;
	    }
	    c->ssl_want = 0;
	} else
#endif
	{
	    n = send(c->fd, c->out + done, c->outlen - done, 0);
	    if (n < 0) {
		if (errno == EINTR) continue;
		if (errno == EAGAIN || errno == EWOULDBLOCK) break;
		conn_closed(c, NULL, strerror(errno));
		break;
	    }
	}
	done += n;
    }
    if (done) {
	memmove(c->out, c->out + done, c->outlen - done);
	c->outlen -= done;
    }
}

/* Receive what has arrived, if the engine has taken all from before. */
static void fill_in(Conn *c)
{
    ssize_t n;

    if (c->phase != OPEN || c->inpos < c->inlen) return;
    c->inpos = c->inlen = 0;
#if HAVE_SSL
    if (c->ssl) {
	int w;
	errno = 0;
	ERR_clear_error();
	n = SSL_read(c->ssl, c->in, sizeof(c->in));
	if (n <= 0) {
	    if ((w = ssl_waits(c, (int)n)) == 0) conn_closed(c, NULL, NULL);
	    else if (w < 0) conn_closed(c, "SSL", ssl_why());
	    return;
	}
	c->ssl_want = 0;
    } else
#endif
    {
	do {
	    n = recv(c->fd, c->in, sizeof(c->in), 0);
	} while (n < 0 && errno == EINTR);
	if (n == 0) conn_closed(c, NULL, NULL);
	else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
	    conn_closed(c, NULL, strerror(errno));
	if (n <= 0) return;
    }
    c->inlen = (int)n;
}

/* what poll() should wait for */
static short conn_events(const Conn *c)
{
    switch (c->phase) {
    case RESOLVING:  return POLLIN;
    case CONNECTING: return POLLOUT;
#if HAVE_SSL
    case HANDSHAKE:  return c->ssl_want ? c->ssl_want : POLLIN;
#endif
    case OPEN:
	return (c->inpos < c->inlen ? 0 : POLLIN) | (!c->outlen ? 0 :
#if HAVE_SSL
	    c->ssl_want ? c->ssl_want :
#endif
	    POLLOUT);
    default: return 0;
    }
}

/* poll() says something happened to c */
static void conn_step(Conn *c)
{
    busy++;
    switch (c->phase) {
    case RESOLVING:
	resolved(c);
	break;
    case CONNECTING: {
	int err = 0;
	socklen_t len = sizeof(err);
	if (getsockopt(c->fd, SOL_SOCKET, SO_ERROR, (void*)&err, &len) < 0)
	    err = errno;
	if (err) addr_failed(c, printai(c->addr), strerror(err));
	else connected(c);
	break;
    }
#if HAVE_SSL
    case HANDSHAKE:
	handshake(c);
	break;
#endif
    case OPEN:
	/* what the server said before it closed comes first */
	fill_in(c);
	flush_out(c);
	break;
    default:
	break;
    }
    busy--;
}

int tfq_open(const char *host, const char *port, int ssl, const char *world,
    const char *myhost)
{
    struct addrinfo hints;
    struct timeval start, now;
    const char *what;
    Conn *c;
    int id, err;

#if HAVE_SSL
    if (ssl && !init_ssl()) {
	set_error(&open_error, "SSL", ssl_why());
	return -1;
    }
#else
    /* If SSL was asked for and can't be had, fail: never quietly connect
     * without it, and send a password in the clear. */
    if (ssl) {
	set_error(&open_error, "SSL", "not supported");
	return -1;
    }
#endif
    free_dead_conns();
    c = XCALLOC(sizeof(*c));
    c->fd = -1;
    c->pid = -1;
    c->state = TFQ_CONNECTING;
#if HAVE_SSL
    c->use_ssl = ssl;
#endif
    c->world = STRDUP(world);
    c->host = STRDUP(host);
    c->port = STRDUP(port);

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = PF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (myhost) {
	/* We don't bother with nonblocking:  this feature is rarely used,
	 * and the address should be numeric or resolvable locally (quickly)
	 * anyway. */
	if ((err = getaddrinfo(myhost, NULL, &hints, &c->myaddr))) {
	    set_error(&open_error, myhost, gai_strerror(err));
	    free_conn(c);
	    return -1;
	}
    }

    hints.ai_flags = AI_NUMERICHOST;
    err = getaddrinfo(host, port, &hints, &c->addrs);
    if (err && !async_name) {
	hints.ai_flags = 0;
	err = getaddrinfo(host, port, &hints, &c->addrs);
	if (err) {
	    set_error(&open_error, NULL, gai_strerror(err));
	    free_conn(c);
	    return -1;
	}
    }
    if (err) {
	c->fd = nonblocking_gethost(host, port, &c->addrs, &c->pid, &what);
	if (c->fd < 0) {
	    set_error(&open_error, what, strerror(errno));
	    free_conn(c);
	    return -1;
	}
	fcntl(c->fd, F_SETFD, FD_CLOEXEC);
    }

    for (id = 0; id < nconns && conns[id]; id++) ;
    if (id == nconns) {
	conns = XREALLOC(conns, (nconns + 8) * sizeof(*conns));
	memset(conns + nconns, 0, 8 * sizeof(*conns));
	nconns += 8;
    }
    conns[id] = c;

    busy++;
    if ((c->addr = c->addrs)) start_connect(c);
    gettime(&start);
    while (!c->dead && c->state == TFQ_CONNECTING) {
	struct pollfd p;
	long ms = -1;
	if (async_conn) {
	    gettime(&now);
	    ms = CONN_WAIT - ((now.tv_sec - start.tv_sec) * 1000L +
		(now.tv_usec - start.tv_usec) / 1000);
	    if (ms <= 0 || ms > CONN_WAIT) break;
	}
	p.fd = c->fd;
	p.events = conn_events(c);
	err = poll(&p, 1, (int)ms);
	if (err > 0) conn_step(c);
	else if (err == 0 || interrupted()) break;
    }
    if (!c->dead && c->phase == RESOLVING)
	conn_hook(c, (H_PENDING, "%% Hostname lookup for %s in progress.",
	    "%s", c->world));
    busy--;
    return id;
}

void tfq_close(int id)
{
    Conn *c = conn(id);
    if (!c) return;
    if (c->phase == OPEN) flush_out(c);
#if HAVE_SSL
    if (c->ssl && c->phase == OPEN) {
	ERR_clear_error();
	SSL_shutdown(c->ssl);
	ERR_clear_error();
    }
#endif
    close_fd(c);
    end_resolver(c, TRUE);
    c->phase = DONE;
    c->state = TFQ_CLOSED;
    c->dead = 1;
    free_dead_conns();
}

int tfq_conn_state(int id)
{
    Conn *c = conn(id);
    /* (text from before it closed may still be unread) */
    return c ? c->state : TFQ_CLOSED;
}

const char *tfq_conn_error(int id)
{
    Conn *c = conn(id);
    const char *why = id < 0 ? open_error : c ? c->error : NULL;
    static char buf[1200];	/* it is used after tfq_close() */
    snprintf(buf, sizeof(buf), "%s", why ? why : "");
    return buf;
}

const char *tfq_conn_cipher(int id)
{
#if HAVE_SSL
    Conn *c = conn(id);
    if (c && c->ssl) return SSL_get_cipher_name(c->ssl);
#endif
    return NULL;
}

const char *tfq_conn_address(int id)
{
    Conn *c = conn(id);
    return (c && c->addr) ? ai_host(c->addr, NULL) : "";
}

int tfq_conn_port(int id)
{
    Conn *c = conn(id);
    int port = 0;
    if (c && c->addr) ai_host(c->addr, &port);
    return port;
}

void tfq_set_keepalive(int id, int on)
{
    Conn *c = conn(id);
    if (c && c->fd >= 0 && c->phase != RESOLVING &&
	setsockopt(c->fd, SOL_SOCKET, SO_KEEPALIVE, (void*)&on, sizeof(on)) < 0)
	    warnprintf("setsockopt KEEPALIVE: %s", strerror(errno));
}

int tfq_bytes_available(int id)
{
    Conn *c = conn(id);
    if (!c) return 0;
    fill_in(c);
    return c->inlen - c->inpos;
}

int tfq_read(int id, char *buf, int size)
{
    Conn *c = conn(id);
    int n;
    if (!c) return 0;
    fill_in(c);
    n = c->inlen - c->inpos;
    if (n > size) n = size;
    memcpy(buf, c->in + c->inpos, n);
    c->inpos += n;
    return n;
}

int tfq_write(int id, const char *buf, int len)
{
    Conn *c = conn(id);
    if (!c || c->phase != OPEN) return -1;
    if (c->outsize - c->outlen < (size_t)len) {
	c->outsize = c->outlen + len + 1024;
	c->out = XREALLOC(c->out, c->outsize);
    }
    memcpy(c->out + c->outlen, buf, len);
    c->outlen += len;
    flush_out(c);
    return c->phase == OPEN ? len : -1;
}

/* Wait for the keyboard, a connection, or a watched descriptor.  Returns 0
 * at the timeout. */
int tfq_wait(long timeout_us)
{
    struct pollfd *p;
    int *ids;
    int i, n = 0, count, ms;

    free_dead_conns();
    p = XMALLOC((1 + nconns + nwatched) * sizeof(*p));
    ids = XMALLOC((1 + nconns) * sizeof(*ids));
    if (watch_input) {
	p[n].fd = STDIN_FILENO;
	p[n].events = POLLIN;
	ids[n++] = -1;
    }
    for (i = 0; i < nconns; i++) {
	if (conns[i] && !conns[i]->dead && conns[i]->fd >= 0 &&
	    (p[n].events = conn_events(conns[i])))
	{
	    p[n].fd = conns[i]->fd;
	    ids[n++] = i;
	}
    }
    for (i = 0; i < nwatched; i++) {
	p[n + i].fd = watched[i];
	p[n + i].events = POLLIN;
    }

    ms = timeout_us < 0 ? -1 : timeout_us / 1000 >= INT_MAX ? INT_MAX :
	(int)((timeout_us + 999) / 1000);
    count = poll(p, n + nwatched, ms);
    input_ready = 0;
    if (count < 0) {
	if (errno != EINTR) core("poll: errno %ld", __FILE__, __LINE__, errno);
	/* If tf stopped reading the keyboard by mistake, the user will
	 * probably panic and hit ^C: recover. */
	watch_input = 1;
	count = 1;
    } else if (count > 0) {
	for (i = 0; i < n; i++) {
	    if (!p[i].revents) continue;
	    if (ids[i] < 0) input_ready = 1;
	    else if (conn(ids[i]) && conns[ids[i]]->fd == p[i].fd)
		conn_step(conns[ids[i]]);
	}
    }
    FREE(p);
    FREE(ids);
    return count;
}

int tfq_input_pending(void)
{
    return input_ready;
}

/* The keyboard is at EOF: don't wait for it any more. */
void stop_input(void)
{
    watch_input = 0;
}

void readers_set(int fd)
{
    int i;
    for (i = 0; i < nwatched; i++)
	if (watched[i] == fd) return;
    if (nwatched == watched_size)
	watched = XREALLOC(watched, (watched_size += 8) * sizeof(*watched));
    watched[nwatched++] = fd;
}

void readers_clear(int fd)
{
    int i;
    for (i = 0; i < nwatched; i++)
	if (watched[i] == fd) {
	    watched[i] = watched[--nwatched];
	    return;
	}
}

/* at a crash: uses nothing that may be corrupted */
void close_all(void)
{
    int fd;
    for (fd = 3; fd < 256; fd++)
	close(fd);
}
