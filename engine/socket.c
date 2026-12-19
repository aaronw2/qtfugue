/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/


/***************************************************************
 * Fugue socket handling
 *
 * Written by Ken Keys
 * Reception and transmission through sockets is handled here.
 * This module also contains the main loop.
 * Multiple sockets handled here.
 * Autologin handled here.
 ***************************************************************/

#include "tfconfig.h"
# include "tfqt.h"
# if HAVE_MCCP
#  include <zlib.h>
# endif
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "history.h"
#include "world.h"
#include "utf8.h"
#include "socket.h"
#include "output.h"
#include "attr.h"
#include "process.h"
#include "macro.h"
#include "keyboard.h"
#include "cmdlist.h"
#include "command.h"
#include "signals.h"
#include "variable.h"	/* set_var_by_*() */

/* The Qt side owns sockets, name lookup and SSL (tfqt.h). */

/* connection states */
typedef enum {
    SS_NEW,		/* brand spanking new */
    SS_RESOLVING,	/* hostname resolution is pending */
    SS_RESOLVED,	/* hostname resolution is complete */
    SS_CONNECTING,	/* connection is pending */
    SS_CONNECTED,	/* connection is established */
    SS_OPEN,		/* open, without a connection */
    SS_ZOMBIE,		/* connection dead, but some text may be unseen */
    SS_DEAD		/* connection dead, and all text has been seen */
} constate_t;

/* flags */
#define SOCKLOGIN	0x01	/* autologin requested by user */
#define SOCKPROMPT	0x02	/* last prompt was definitely a prompt */
#define SOCKPROXY	0x04	/* indirect connection through proxy server */
#define SOCKTELNET	0x08	/* server supports telnet protocol */
#define SOCKMAYTELNET	0x10	/* server might support telnet protocol */
#define SOCKCOMPRESS	0x20	/* server has enabled MCCP v1 or v2 */
#define SOCKECHO	0x80	/* receive all sent text (loopback) */

VEC_TYPEDEF(telnet_opts, 256);

typedef struct Sock {		/* an open connection to a server */
    int fd;			/* tfq_open()'s id of the connection, or -1 */
    const char *host, *port;	/* server address, human readable */
    const char *myhost;		/* explicit client address, human readable */
    telnet_opts tn_us;		/* our telnet options */
    telnet_opts tn_us_tog;	/* our telnet options we want changed */
    telnet_opts tn_them;	/* server's telnet options */
    telnet_opts tn_them_tog;	/* server's telnet options we want changed */
    constate_t constate;	/* connection state */
    unsigned char flags;	/* SOCK* flags */
    short numquiet;		/* # of lines to gag after connecting */
    struct World *world;	/* world to which socket is connected */
    struct Sock *next, *prev;	/* next/prev sockets in linked list */
    Stringp buffer;		/* buffer for incoming characters */
    Stringp subbuffer;		/* buffer for incoming characters */
    Queue queue;		/* queue of incoming lines */
    conString *prompt;		/* prompt from server */
    struct timeval prompt_timeout; /* when does unterm'd line become a prompt */
    int ttype;			/* index into enum_ttype[] */
    attr_t attrs;		/* current text attributes */
    attr_t prepromptattrs;	/* text attributes before implicit prompt */
    unsigned long alert_id;	/* id of last alert on this socket */
    struct timeval time[2];	/* time of last receive/send */
    char fsastate;		/* parser finite state automaton state */
    char substate;		/* parser fsa state for telnet subnegotiation */
#if HAVE_MCCP
    z_stream *zstream;		/* state of compressed stream */
#endif
} Sock;

static Sock *find_sock(const char *name);
static void  wload(World *w);
static int   fg_sock(Sock *sock, int quiet);
static int   opensock(World *world, int flags);
static int   establish(Sock *new);
static int   finish_connecting(Sock *sock);
static void  nuke_dead_socks(void);
static void  nukesock(Sock *sock);
static void  handle_prompt(String *str, int offset, int confirmed);
static void  handle_implicit_prompt(void);
static void  show_prompt(Sock *sock);
static void  unprompt(Sock *sock);
static void  test_prompt(void);
static void  schedule_prompt(Sock *sock);
static void  handle_socket_lines(void);
static int   handle_socket_input(const char *simbuffer, int simlen);
static int   transmit(const char *s, unsigned int len);
static void  telnet_send(String *cmd);
static void  telnet_subnegotiation(void);
static void  f_telnet_recv(int cmd, int opt);
static int   is_quiet(const char *str);
static int   is_bamf(const char *str);
static void  do_naws(Sock *sock);
static void  telnet_debug(const char *dir, const char *str, int len);
static void  preferred_telnet_options(void);
static void  killsock(Sock *sock);

#define zombiesock(sock)	killsock(sock)
#define flushxsock() \
    do { if (xsock->queue.list.head) handle_socket_lines(); } while (0)

#define telnet_recv(cmd, opt)	f_telnet_recv((UCHAR)cmd, (UCHAR)opt);
#define no_reply(str) telnet_debug("sent", "[no reply (" str ")", 0)

#ifndef PROC_WAIT
#define PROC_WAIT 100000
#endif

#define SPAM (4*1024)		/* break loop if this many chars are received */

static Sock *hsock = NULL;	/* head of socket list */
static Sock *tsock = NULL;	/* tail of socket list */
static Sock *fsock = NULL;	/* foreground socket */
static int dead_socks = 0;	/* Number of unnuked dead sockets */
static int socks_with_lines = 0;/* Number of socks with queued received lines */
static struct timeval prompt_timeout = {0,0};
static const char *telnet_label[0x100];
STATIC_BUFFER(telbuf);

#define MAXQUIET        25	/* max # of lines to suppress during login */

/* Note: many telnet servers send DO ECHO and DO SGA together to mean
 * character-at-a-time mode.
 */

/* TELNET special characters (RFC 854) */
#define TN_EOR		((char)239)	/* end of record (RFC 885) */
#define TN_SE		((char)240)	/* subnegotiation end */
#define TN_NOP		((char)241)	/* no operation */
#define TN_DATA_MARK	((char)242)	/* (not used) */
#define TN_BRK		((char)243)	/* break (not used) */
#define TN_IP		((char)244)	/* interrupt process (not used) */
#define TN_AO		((char)245)	/* abort output (not used) */
#define TN_AYT		((char)246)	/* are you there? (not used) */
#define TN_EC		((char)247)	/* erase character (not used) */
#define TN_EL		((char)248)	/* erase line (not used) */
#define TN_GA		((char)249)	/* go ahead */
#define TN_SB		((char)250)	/* subnegotiation begin */
#define TN_WILL		((char)251)	/* I offer to ~, or ack for DO */
#define TN_WONT		((char)252)	/* I will stop ~ing, or nack for DO */
#define TN_DO		((char)253)	/* Please do ~?, or ack for WILL */
#define TN_DONT		((char)254)	/* Stop ~ing!, or nack for WILL */
#define TN_IAC		((char)255)	/* telnet Is A Command character */

/* TELNET options (RFC 855) */		/* RFC# - description */
#define TN_BINARY	((char)0)	/*  856 - transmit binary */
#define TN_ECHO		((char)1)	/*  857 - echo */
#define TN_SGA		((char)3)	/*  858 - suppress GA (not used) */
#define TN_STATUS	((char)5)	/*  859 - (not used) */
#define TN_TIMING_MARK	((char)6)	/*  860 - (not used) */
#define TN_TTYPE	((char)24)	/* 1091 - terminal type */
#define TN_SEND_EOR	((char)25)	/*  885 - transmit EOR */
#define TN_NAWS		((char)31)	/* 1073 - negotiate about window size */
#define TN_TSPEED	((char)32)	/* 1079 - terminal speed (not used) */
#define TN_FLOWCTRL	((char)33)	/* 1372 - (not used) */
#define TN_LINEMODE	((char)34)	/* 1184 - (not used) */
#define TN_XDISPLOC	((char)35)	/* 1096 - (not used) */
#define TN_ENVIRON	((char)36)	/* 1408 - (not used) */
#define TN_AUTH		((char)37)	/* 1416 - (not used) */
#define TN_NEW_ENVIRON	((char)39)	/* 1572 - (not used) */
#define TN_CHARSET	((char)42)	/* 2066 - (not used) */
/* 85 & 86 are not standard.  See http://www.randomly.org/projects/MCCP/ */
#define TN_COMPRESS	((char)85)	/* MCCP v1 */
#define TN_COMPRESS2	((char)86)	/* MCCP v2 */

#define UCHAR		unsigned char

#define tn_send_opt(cmd, opt) \
    ( Sprintf(telbuf, "%c%c%c", TN_IAC, (cmd), (opt)), telnet_send(telbuf) )

#define TELOPT(sock, field, opt) \
	VEC_ISSET((UCHAR)(opt), &(sock)->tn_ ## field)
#define SET_TELOPT(sock, field, opt) \
	VEC_SET((UCHAR)(opt), &(sock)->tn_ ## field)
#define CLR_TELOPT(sock, field, opt) \
	VEC_CLR((UCHAR)(opt), &(sock)->tn_ ## field)

#define DO(opt)		( tn_send_opt(TN_DO,   (opt)) )
#define DONT(opt)	( tn_send_opt(TN_DONT, (opt)) )
#define WILL(opt)	( tn_send_opt(TN_WILL, (opt)) )
#define WONT(opt)	( tn_send_opt(TN_WONT, (opt)) )

#define ANSI_CSI	'\233'	/* ANSI terminal Command Sequence Intro */

#if HAVE_MCCP /* hack for broken MCCPv1 subnegotiation */
char mccp1_subneg[] = { TN_IAC, TN_SB, TN_COMPRESS, TN_WILL, TN_SE };
#endif

Sock *xsock = NULL;		/* current (transmission) socket */
int quit_flag = FALSE;		/* Are we all done? */
int active_count = 0;		/* # of (non-current) active sockets */
String *incoming_text = NULL;
const int feature_IPv6 = 1;
const int feature_MCCPv1 = HAVE_MCCP - 0;
const int feature_MCCPv2 = HAVE_MCCP - 0;
#if TF_QT
const int feature_ssl = 1;	/* QSslSocket; a connection fails cleanly if
				 * Qt has no TLS backend */
#endif
const int feature_SOCKS = 0;

static const char *CONFAIL_fmt = "%% Connection to %s failed: %s: %s";

#define CONFAILHP(sock, why) \
do { \
    do_hook(H_CONFAIL, "%% Unable to connect to %s: %s %s: %s", "%s %s %s: %s", \
        (sock)->world->name, (sock)->world->host, (sock)->world->port, (why)); \
    oflush(); \
} while (0)

#define CONFAIL(sock, what, why) \
do { \
    do_hook(H_CONFAIL, CONFAIL_fmt, "%s %s %s", \
	(sock)->world->name, (what), (why)); \
    oflush(); \
} while (0)

#define DISCON(where, what, why) \
    do_hook(H_DISCONNECT, "%% Connection to %s closed: %s: %s", "%s %s: %s", \
	where, what, why)


/* initialize socket.c data */
void init_sock(void)
{
    int i;

    /* Qt resolves names and connects in the background */
    set_var_by_id(VAR_async_conn, 1);
    set_var_by_id(VAR_async_name, 1);

    for (i = 0; i < 0x100; i++) telnet_label[i] = NULL;

    telnet_label[(UCHAR)TN_BINARY]	= "BINARY";
    telnet_label[(UCHAR)TN_ECHO]	= "ECHO";
    telnet_label[(UCHAR)TN_SGA]		= "SUPPRESS-GO-AHEAD";
    telnet_label[(UCHAR)TN_STATUS]	= "STATUS";
    telnet_label[(UCHAR)TN_TIMING_MARK]	= "TIMING-MARK";
    telnet_label[(UCHAR)TN_TTYPE]	= "TERMINAL-TYPE";
    telnet_label[(UCHAR)TN_SEND_EOR]	= "SEND-EOR";
    telnet_label[(UCHAR)TN_NAWS]	= "NAWS";
    telnet_label[(UCHAR)TN_TSPEED]	= "TSPEED";
    telnet_label[(UCHAR)TN_FLOWCTRL]	= "TOGGLE-FLOW-CONTROL";
    telnet_label[(UCHAR)TN_LINEMODE]	= "LINEMODE";
    telnet_label[(UCHAR)TN_XDISPLOC]	= "XDISPLOC";
    telnet_label[(UCHAR)TN_ENVIRON]	= "ENVIRON";
    telnet_label[(UCHAR)TN_AUTH]	= "AUTHENTICATION";
    telnet_label[(UCHAR)TN_NEW_ENVIRON]	= "NEW-ENVIRON";
    telnet_label[(UCHAR)TN_CHARSET]	= "CHARSET";
    telnet_label[(UCHAR)TN_COMPRESS]	= "COMPRESS";
    telnet_label[(UCHAR)TN_COMPRESS2]	= "COMPRESS2";
    telnet_label[(UCHAR)TN_EOR]		= "EOR";
    telnet_label[(UCHAR)TN_SE]		= "SE";
    telnet_label[(UCHAR)TN_NOP]		= "NOP";
    telnet_label[(UCHAR)TN_DATA_MARK]	= "DATA-MARK";
    telnet_label[(UCHAR)TN_BRK]		= "BRK";
    telnet_label[(UCHAR)TN_IP]		= "IP";
    telnet_label[(UCHAR)TN_AO]		= "AO";
    telnet_label[(UCHAR)TN_AYT]		= "AYT";
    telnet_label[(UCHAR)TN_EC]		= "EC";
    telnet_label[(UCHAR)TN_EL]		= "EL";
    telnet_label[(UCHAR)TN_GA]		= "GA";
    telnet_label[(UCHAR)TN_SB]		= "SB";
    telnet_label[(UCHAR)TN_WILL]	= "WILL";
    telnet_label[(UCHAR)TN_WONT]	= "WONT";
    telnet_label[(UCHAR)TN_DO]		= "DO";
    telnet_label[(UCHAR)TN_DONT]	= "DONT";
    telnet_label[(UCHAR)TN_IAC]		= "IAC";

}

#define set_min_earliest(tv) \
    do { \
	if (earliest.tv_sec == 0 || (tvcmp(&tv, &earliest) < 0)) { \
	    earliest = tv; \
	} \
    } while (0)

#if TF_QT
/* Make <name> the foreground world before running a line typed in its tab,
 * so the line goes where the user typed it.  A tab whose world has no
 * socket (never connected, or gone) gets no world, never another world's. */
void tfq_set_fg(const char *name)
{
    Sock *sock = NULL;
    World *world;

    if (name && *name && (world = find_world(name)))
	sock = world->sock;
    if (sock != fsock)
	fg_sock(sock, TRUE);
}

/* The world of the tab the GUI shows: the foreground world, so the status
 * line's @world is the tab's.  A line typed for another world (a macro
 * running there) makes that world foreground for the line, then this one
 * is again. */
static char *shown_world = NULL;
static int restore_shown = 0;

/* Hand the GUI's next line to tf's input buffer, one at a time.
 * Inside a tf read() (e.g. a confirmation), the line answers it, so the
 * foreground world isn't changed. */
static void take_gui_input(void)
{
    const char *world, *line;
    int kind;

    if (!tfq_next_input(&world, &line, &kind))
	return;
    if (kind == TFQ_INPUT_FOREGROUND) {
	if (shown_world) FREE(shown_world);
	shown_world = STRDUP(world);
	if (!read_depth)
	    tfq_set_fg(shown_world);
	return;
    }
    if (kind == TFQ_INPUT_TYPED && !read_depth) {
	tfq_set_fg(world);
	restore_shown = strcmp(world, shown_world ? shown_world : "") != 0;
    }
    tfq_submit_line(line, strlen(line));
}
#endif /* TF_QT */

/* main_loop
 * Waits in tfq_wait() until something happens: text from a server, input
 * from the user, output of a /quote !, or the time of the earliest process,
 * prompt or refresh.  Signal processing and garbage collection is done at
 * the beginning of each loop, where we're in a "clean" state.  Recursion (tf
 * read()) is a nested main_loop.
 */
void main_loop(void)
{
    static struct timeval now, earliest;    /* static, for recursion */
    Sock *sock;
    static int depth = 0;
    int old_from_server = from_server;
    long timeout_us;
    int procs;
#if !TF_QT
    int woken;
#endif
    STATIC_STRING(low_memory_msg,
	"% WARNING: memory is low.  Try reducing history sizes.", 0);

#define wait_at_most(us) \
    do { if (timeout_us < 0 || timeout_us > (us)) timeout_us = (us); } while (0)

    /* a trigger's tf read() waits here: typed lines are the user's */
    from_server = 0;
    depth++;
    while (!quit_flag) {
        if (depth > 1 && interrupted()) break;

#if !TF_QT
        /* at loop beginning in case of signals before main_loop() */
        process_signals();
#endif

        /* at loop beginning in case of processes before main_loop() */
        gettime(&now);
        if (proctime.tv_sec && tvcmp(&proctime, &now) <= 0)
	    runall(0, NULL); /* run timed processes */

        if (low_memory_warning) {
            low_memory_warning = 0;
	    tfputline(low_memory_msg, tferr);
        }

        if (quit_flag) break;

        /* figure out when the next timed event is */
        gettime(&now);
        earliest = proctime;
	{
	    int n = 0;
	    for (sock = hsock; sock; sock = sock->next)
		if (sock->queue.list.head) n++;
	    if (n != socks_with_lines) {
		internal_error(__FILE__, __LINE__,
		    "socks_with_lines (%d) is not correct (%d)!",
		    socks_with_lines, n);
		socks_with_lines = n;
	    }
	}
	if (socks_with_lines)
	    earliest = now;
        if (prompt_timeout.tv_sec > 0) {
	    set_min_earliest(prompt_timeout);
	}
#if !TF_QT
        if (visual && alert_timeout.tv_sec > 0) {
            if (tvcmp(&alert_timeout, &now) < 0) {
		clear_alert();
	    } else {
		set_min_earliest(alert_timeout);
            }
	}
#endif
	/* the status line's clock, once a minute */
        if ((TF_QT || visual) && clock_update.tv_sec > 0) {
            if (now.tv_sec >= clock_update.tv_sec)
                update_status_field(NULL, STAT_CLOCK);
	    set_min_earliest(clock_update);
        }

        /* must be after all possible output and before waiting */
        oflush();
#if TF_QT
	if (need_refresh) do_refresh();
	get_window_size();	/* the window may have been resized */
	tfq_flush_status();
	if (!pending_line)
	    take_gui_input();
#endif

        if (pending_line || pending_input || tfq_input_pending()) {
            timeout_us = 0;
        } else if (earliest.tv_sec) {
            if (tvcmp(&earliest, &now) <= 0) {
                timeout_us = 0;
            } else {
		struct timeval tv;
                tvsub(&tv, &earliest, &now);
		timeout_us = tv.tv_sec > 1000000 ? 1000000 * 1000L :
		    tv.tv_sec * 1000000L + tv.tv_usec;
            }
        } else {
	    timeout_us = -1;
	}

#if !TF_QT
        if (need_refresh)
	    wait_at_most(visual ? 0 : refreshtime);
        if (visual && need_more_refresh)
	    wait_at_most(1000000);
#endif

	/* /quote ! waits for its command's output */
	procs = procs_waiting();
	if (procs > 1) {
	    proctime = now;
	    timeout_us = 0;
	}
#if TF_QT
	/* Qt's event loop doesn't watch the pipe: look again soon */
	else if (procs)
	    wait_at_most(PROC_WAIT);
#endif

	/* handle_socket_input() stops after SPAM characters.  The rest is
	 * already here, so nothing would announce it again: don't sleep on
	 * it. */
	for (sock = hsock; sock && timeout_us != 0; sock = sock->next) {
	    if (sock->constate == SS_CONNECTED && sock->fd >= 0 &&
		(sock == fsock || background) &&
		(tfq_bytes_available(sock->fd) > 0 ||
		tfq_conn_state(sock->fd) == TFQ_CLOSED))
		    timeout_us = 0;
	}

	/* With a zero timeout this only looks at what has happened. */
#if TF_QT
	tfq_wait(timeout_us);

	/* Typed lines go before socket data that arrived during the same
	 * wait: a /def typed before a line arrives applies to that line. */
	if (!pending_line)
	    take_gui_input();

	/* a typed line (not inside a tf read(): read() takes it itself) */
	if (pending_line && !read_depth) {
	    gettime(&keyboard_time);
	    handle_input_line();
	    if (restore_shown) {
		restore_shown = 0;
		tfq_set_fg(shown_world);
	    }
	}
#else
	woken = tfq_wait(timeout_us);
	if (!woken)
	    do_refresh();
	if (pending_input || tfq_input_pending()) {
	    do_refresh();
	    if (!handle_keyboard_input(tfq_input_pending()))
		stop_input();	/* it is at EOF */
	}
#endif

	/* connections */
	for (sock = hsock; sock; sock = sock->next) {
	    xsock = sock;
	    if (sock->constate == SS_CONNECTING && sock->fd >= 0) {
		finish_connecting(sock);
	    } else if (sock->constate == SS_CONNECTED && sock->fd >= 0) {
		if ((sock == fsock || background) &&
		    (tfq_bytes_available(sock->fd) > 0 ||
		    tfq_conn_state(sock->fd) == TFQ_CLOSED))
		{
		    handle_socket_input(NULL, 0);
		}
	    }
	    if (xsock->queue.list.head)
		handle_socket_lines();

	    /* A partial line past prompt_timeout becomes a prompt. */
	    if (xsock->prompt_timeout.tv_sec) {
		gettime(&now);
		if (tvcmp(&xsock->prompt_timeout, &now) < 0) {
		    handle_implicit_prompt();
		}
	    }
	}

	/* fsock and/or xsock may have changed during loop above. */
	xsock = fsock;

	if (prompt_timeout.tv_sec > 0) {
	    /* reset global prompt timeout */
	    prompt_timeout = tvzero;
	    for (sock = hsock; sock; sock = sock->next)
		schedule_prompt(sock);
	}

        if (pending_line && read_depth) {    /* end of tf read() */
            pending_line = FALSE;
            break;
        }

        /* garbage collection */
        if (depth == 1) {
            if (dead_socks) nuke_dead_socks(); /* at end in case of quitdone */
            nuke_dead_macros();
            nuke_dead_procs();
        }
    }

    /* end of loop */
    from_server = old_from_server;
    if (!--depth) {
	fsock = NULL;
	xsock = NULL;
        while (hsock) nukesock(hsock);
    }
}

int sockecho(void)
{
    return !xsock || (xsock && !TELOPT(xsock, them, TN_ECHO));
}

#if TF_QT	/* the terminal program's are in text/net.c */
void close_all(void)
{
}

void readers_clear(int fd)
{
}

void readers_set(int fd)
{
}
#endif

int tog_bg(Var *var)
{
    return 1;	/* main_loop() looks at it */
}

int tog_keepalive(Var *var)
{
    Sock *sock;
    int flags;

    flags = keepalive;
    for (sock = hsock; sock; sock = sock->next) {
	if (sock->constate != SS_CONNECTED) continue;
	tfq_set_keepalive(sock->fd, flags);
    }
    return 1;
}

/* get name of foreground world */
const char *fgname(void)
{
    return fsock ? fsock->world->name : NULL;
}

/* get current operational world */
World *xworld(void)
{
    return xsock ? xsock->world : NULL;
}

int xsock_is_fg(void)
{
    return xsock == fsock;
}

int have_active_socks(void)
{
    Sock *sock;

    for (sock = hsock; sock; sock = sock->next) {
	if (sock->world->screen->nnew || sock->queue.list.head)
	    return 1;
    }
    return 0;
}

/* set alert_id on xsock, so fg_sock can decide whether to clear alert */
void xsock_alert_id(void)
{
    if (xsock)
	xsock->alert_id = alert_id;
}

struct timeval *socktime(const char *name, int dir)
{
    Sock *sock;
    sock = *name ? find_sock(name) : xsock;
    if (!sock) return NULL;
    return &sock->time[dir];
}

static Sock *find_sock(const char *name)
{
    Sock *sock;

    /* It is possible to (briefly) have multiple sockets with the same name,
     * if at most one is alive.  The alive socket is the most interesting,
     * and it will be closer to the tail, so we search backwards.
     */
    for (sock = tsock; sock; sock = sock->prev)
        if (sock->world && cstrcmp(sock->world->name, name) == 0)
            return sock;
    return NULL;
}

/* load macro file for a world */
static void wload(World *w)
{
    const char *mfile;
    if (restriction >= RESTRICT_FILE) return;
    if (!(mfile = world_mfile(w)) || !*mfile) return;
    if (is_restricted(RESTRICT_FILE))
	restricted_error();
    else
	do_file_load(mfile, FALSE);
}

int world_hook(const char *fmt, const char *name)
{
    return do_hook(H_WORLD, virtscreen ? NULL : fmt, "%s",
	name ? name : "");
}

/* bring a socket into the foreground */
static int fg_sock(Sock *sock, int quiet)
{
    static int depth = 0;

    if (depth) {
        eprintf("illegal reentry");
        return 0;
    }

    if (sockecho() != (!sock || !TELOPT(sock, them, TN_ECHO)))
        set_refresh_pending(REF_LOGICAL);

    xsock = sock;
    if (sock == fsock) return 2;  /* already there */

    if (fsock) {                          /* the socket being backgrounded... */
	/* ...has new text */
        if (fsock->world->screen->nnew || fsock->queue.list.head) {
	    fsock->world->screen->active = 1;
            ++active_count;
            update_status_field(NULL, STAT_ACTIVE);
	/* ...is dead, with all text seen */
        } else if (fsock->constate == SS_ZOMBIE) {
            fsock->constate = SS_DEAD;
	    dead_socks++;
	}
    }
    fsock = sock;
    depth++;

    if (!virtscreen) update_status_field(NULL, STAT_WORLD);
#if !TF_QT
    hide_screen(NULL);
#endif

    if (sock) {
	if (sock->alert_id == alert_id) {
	    clear_alert();
	    sock->alert_id = 0;
	}
        if (sock->world->screen->active) {
	    sock->world->screen->active = 0;
            --active_count;
            update_status_field(NULL, STAT_ACTIVE);
        }
        fg_screen = sock->world->screen;
#if !TF_QT
	unhide_screen(fg_screen); /* must do before hook which might oflush */
#endif
	tfq_world_event(sock->world->name, TFQ_WORLD_FOREGROUND);
        world_hook((sock->constate >= SS_ZOMBIE) ?
            "---- World %s (dead) ----" : "---- World %s ----",
           sock->world->name);
	switch_screen(quiet || !bg_output);
        tog_lp(NULL);
#if !TF_QT
        update_prompt(sock->prompt, 1);
#endif
        if (sockmload) wload(sock->world);
    } else {
        fg_screen = default_screen;
#if !TF_QT
	unhide_screen(fg_screen);
#endif
        world_hook("---- No world ----", NULL);
	switch_screen(quiet || !bg_output);
#if !TF_QT
        update_prompt(NULL, 1);
#endif
    }
    depth--;
    return 1;
}

struct Value *handle_fg_command(String *args, int offset)
{
    int opt, nosock = FALSE, noerr = FALSE, quiet = FALSE;
    int num = 0;
    ValueUnion uval;
    Sock *sock;

    startopt(CS(args), "nlqs<>c#");
    while ((opt = nextopt(NULL, &uval, NULL, &offset))) {
        switch (opt) {
        case 'n':  nosock = TRUE;  break;
        case 's':  noerr = TRUE;  break;
        case 'l':  break;  /* accepted and ignored */
        case 'q':  quiet = TRUE; break;
        case '<':  num = -1;  break;
        case '>':  num =  1;  break;
        case 'c':  num = uval.ival; break;
        default:   return shareval(val_zero);
        }
    }

    if (nosock) {
        return newint(fg_sock(NULL, quiet));

    } else if (num) {
        Sock *stop;
        if (!hsock) return shareval(val_zero);
        stop = sock = (fsock ? fsock : hsock);
        do {
	    sock = (num > 0) ?
		(sock->next ? sock->next : hsock) :
		(sock->prev ? sock->prev : tsock);
	    num += (num<0) ? 1 : -1;
        } while (num && sock != stop);
        return newint(fg_sock(sock, quiet));
    }

    sock = (!(args->len - offset)) ? hsock : find_sock(args->data + offset);
    if (!sock) {
        if (!noerr) eprintf("no socket named '%s'", args->data + offset);
        return shareval(val_zero);
    }
    return newint(fg_sock(sock, quiet));
}

/* openworld
 * If (name && port), they are used as hostname and port number.
 * If (!port), name is used as the name of a world.  A NULL or empty name
 * corresponds to the first defined world.  A NULL name should be used for
 * the initial automatic connection, an empty name should be used for any
 * other unspecified connection.
 */
int openworld(const char *name, const char *port, int flags)
{
    World *world = NULL;

    if (!(flags & (CONN_FG | CONN_BG)))
	flags |= (xsock == fsock) ? CONN_FG : CONN_BG;
    xsock = NULL;
    if (!port) {
        world = find_world(name);
        if (!world) {
            if (name) {
		/* not H_CONFAIL (it needs a Sock, we haven't made one yet) */
                eprintf("%s: %s",
                    *name ? name : "default world", "no such world");
            } else {
                world_hook("---- No world ----", NULL);
	    }
	}
    } else {
        if (restriction >= RESTRICT_WORLD)
            eprintf("arbitrary connections restricted");
        else {
            world = new_world(NULL, "", name, port, "", "", "",
		WORLD_TEMP | ((flags & CONN_SSL) ? WORLD_SSL : 0), "");
        }
    }

    return world ? opensock(world, flags) : 0;
}

static int opensock(World *world, int flags)
{
    /* read each variable once: they can be unset (NULL) */
    const char *proxy = proxy_host, *pport = proxy_port, *myhost = tfhost;
    Sock *sock;
    int id;

    {
	/* QtFugue may keep the character and password (its settings, or the
	 * system's password manager): they replace the world's own */
	const char *character, *pass;
	if (tfq_credentials(world->name, &character, &pass)) {
	    if (world->character) FREE(world->character);
	    if (world->pass) FREE(world->pass);
	    world->character = *character ? STRDUP(character) : NULL;
	    world->pass = *pass ? STRDUP(pass) : NULL;
	}
    }

    if (world->sock) {
        if (world->sock->constate < SS_ZOMBIE) {
            eprintf("socket to %s already exists", world->name);
            return 0;
        }
        /* recycle existing Sock */
	if (world->sock->constate == SS_DEAD)
	    dead_socks--;
        xsock = world->sock;

    } else {
        /* create and initialize new Sock */
        if (!(xsock = world->sock = (Sock *) MALLOC(sizeof(struct Sock)))) {
            eprintf("opensock: not enough memory");
            return 0;
        }
        if (!world->screen)
            world->screen = new_screen(hist_getsize(world->history));
        xsock->world = world;
        xsock->prev = tsock;
        tsock = *(tsock ? &tsock->next : &hsock) = xsock;
        xsock->prompt = NULL;
	xsock->prompt_timeout = tvzero;
        xsock->next = NULL;
	xsock->myhost = NULL;
    }
    Stringninit(xsock->buffer, 80);  /* data must be allocated */
    Stringninit(xsock->subbuffer, 1);
    init_queue(&xsock->queue);
    xsock->host = NULL;
    xsock->port = NULL;
    xsock->ttype = -1;
    xsock->fd = -1;
    xsock->fsastate = '\0';
    xsock->substate = '\0';
    xsock->attrs = 0;
    xsock->prepromptattrs = 0;
    xsock->alert_id = 0;
#if HAVE_MCCP
    xsock->zstream = NULL;
#endif
    VEC_ZERO(&xsock->tn_them);
    VEC_ZERO(&xsock->tn_them_tog);
    VEC_ZERO(&xsock->tn_us);
    VEC_ZERO(&xsock->tn_us_tog);
    xsock->constate = SS_NEW;
    xsock->flags = 0;
    gettime(&xsock->time[SOCK_SEND]);
    xsock->time[SOCK_RECV] = xsock->time[SOCK_SEND];

    if ((flags & CONN_QUIETLOGIN) && (flags & CONN_AUTOLOGIN) &&
	world_character(world))
    {
	xsock->numquiet = MAXQUIET;
    } else {
	xsock->numquiet = 0;
    }

    if (flags & CONN_FG)
	fg_sock(xsock, FALSE); /* XXX 2nd arg??? */

    if (flags & CONN_AUTOLOGIN) xsock->flags |= SOCKLOGIN;
    if (world->flags & WORLD_ECHO) xsock->flags |= SOCKECHO;

    if (!world->host) {
	/* opening a connectionless socket */
        xsock->constate = SS_OPEN;
        return establish(xsock);
    } else if (!(world->flags & WORLD_NOPROXY) && proxy && *proxy) {
	/* open a connection through a proxy */
        xsock->flags |= SOCKPROXY;
        xsock->host = STRDUP(proxy);
        xsock->port = STRDUP((pport && *pport) ? pport : "23");
    } else {
	/* open a connection directly */
        xsock->host = STRDUP(world->host);
        xsock->port = STRDUP(world->port);
    }

    xsock->flags |= SOCKMAYTELNET;

    if (world->myhost && *world->myhost)
	xsock->myhost = STRDUP(world->myhost);
    else if (myhost)
	xsock->myhost = STRDUP(myhost);
    else
	xsock->myhost = NULL;

#if TF_QT
    if (xsock->myhost)
	warnprintf("%s: choosing the local address (myhost) is not supported",
	    world->name);
#endif
    sock = xsock;
    sock->constate = SS_CONNECTING;
    id = tfq_open(sock->host, sock->port,
	(flags & CONN_SSL) || (world->flags & WORLD_SSL), world->name,
	sock->myhost);
    xsock = sock;
    if (id < 0) {
	CONFAILHP(xsock, tfq_conn_error(-1));
	killsock(xsock);  /* can't nukesock(), this Sock may be recycled. */
	return 0;
    }
    if (sock->constate != SS_CONNECTING) {	/* a hook disconnected it */
	tfq_close(id);
	return 0;
    }
    sock->fd = id;
    tfq_world_event(world->name, TFQ_WORLD_CONNECTING);
#if TF_QT	/* the terminal program says this for each address */
    do_hook(H_PENDING, "%% Trying to connect to %s: %s %s.", "%s %s %s",
	world->name, sock->host, sock->port);
#endif
    return finish_connecting(sock);
}

/* See how a SS_CONNECTING sock is doing.  Returns 2 if it isn't connected
 * yet, 1 if it is now, and 0 if it failed. */
static int finish_connecting(Sock *sock)
{
    xsock = sock;
    if (sock->constate != SS_CONNECTING || sock->fd < 0) return 0;
    switch (tfq_conn_state(sock->fd)) {
    case TFQ_CONNECTING:
	return 2;
    case TFQ_CONNECTED:
	sock->constate = SS_CONNECTED;
	return establish(sock);
    default:
	CONFAIL(sock, sock->host ? sock->host : "connect",
	    tfq_conn_error(sock->fd));
	killsock(sock);
	return 0;
    }
}

static int establish(Sock *sock)
{
    xsock = sock;

    if (xsock->constate == SS_CONNECTED && tfq_conn_port(xsock->fd) == 23)
	xsock->flags |= SOCKTELNET;
    if (xsock->constate == SS_CONNECTED && keepalive)
	tfq_set_keepalive(xsock->fd, 1);


    /* atomicness ends here */

    if (xsock == fsock)   /* possible for a recycled zombie */
        update_status_field(NULL, STAT_WORLD);

    if (xsock->flags & SOCKTELNET)
        preferred_telnet_options();

    if (sock->flags & SOCKPROXY) {
        FREE(sock->host);
        FREE(sock->port);
        sock->host = STRDUP(sock->world->host);
        sock->port = STRDUP(sock->world->port);
        do_hook(H_PROXY, "", "%s", sock->world->name);
    }

    tfq_world_event(sock->world->name, TFQ_WORLD_CONNECTED);
    wload(sock->world);

    if (!(sock->flags & SOCKPROXY)) {
	if (sock->fd >= 0 && tfq_conn_cipher(sock->fd))
	    do_hook(H_CONNECT, "%% Connected to %s using cipher %s.", "%s %s",
		sock->world->name, tfq_conn_cipher(sock->fd));
	else
	    do_hook(H_CONNECT, "%% Connected to %s.", "%s", sock->world->name);

        if (login && sock->flags & SOCKLOGIN) {
            if (world_character(sock->world) && world_pass(sock->world))
                do_hook(H_LOGIN, NULL, "%s %s %s", sock->world->name,
                    world_character(sock->world), world_pass(sock->world));
            sock->flags &= ~SOCKLOGIN;
        }
    }

    return 1;
}

/* clear most of sock's fields, but leave it consistent and extant */
static void killsock(Sock *sock)
{
    if (sock->constate >= SS_ZOMBIE) return;
    sock->constate = SS_ZOMBIE;
    sock->fsastate = '\0';
    sock->attrs = 0;
    sock->prompt_timeout = tvzero;	/* the partial line is freed below */
    VEC_ZERO(&sock->tn_them);
    VEC_ZERO(&sock->tn_them_tog);
    VEC_ZERO(&sock->tn_us);
    VEC_ZERO(&sock->tn_us_tog);
    Stringfree(sock->buffer);
    Stringfree(sock->subbuffer);

    unprompt(sock);

    if (sock->host) FREE(sock->host);
    if (sock->port) FREE(sock->port);
    if (sock->myhost) FREE(sock->myhost);
    sock->host = sock->port = sock->myhost = NULL;

    if (sock->fd >= 0) {
        tfq_close(sock->fd);
        sock->fd = -1;
    }
#if HAVE_MCCP
    if (sock->zstream) {
	inflateEnd(sock->zstream);
	FREE(sock->zstream);
    }
#endif
    if (sock == fsock)
	update_status_field(NULL, STAT_WORLD);
    if (sock->world)
	tfq_world_event(sock->world->name, TFQ_WORLD_DISCONNECTED);
}

/* nukesock
 * Remove socket from list and free memory.  Should only be called on a
 * Sock which is known to have no references other than the socket list.
 */
static void nukesock(Sock *sock)
{
    if (sock->queue.list.head) {
	internal_error(__FILE__, __LINE__, "socket %s has unprocessed lines",
	    !sock ? "!sock" :
	    !sock->world ? "!sock->world" :
	    sock->world->name);
	socks_with_lines--;
    }
    if (sock == xsock) xsock = NULL;
    sock->world->sock = NULL;
    killsock(sock);
    *((sock == hsock) ? &hsock : &sock->prev->next) = sock->next;
    *((sock == tsock) ? &tsock : &sock->next->prev) = sock->prev;
    if (sock->world->screen->active) {
	sock->world->screen->active = 0;
        --active_count;
        update_status_field(NULL, STAT_ACTIVE);
    }
    if (sock->world->flags & WORLD_TEMP) {
        nuke_world(sock->world);
        sock->world = NULL;
    }
    FREE(sock);
}


/* delete all dead sockets */
static void nuke_dead_socks(void)
{
    Sock *sock, *next;

    for (sock = hsock; sock; sock = next) {
        next = sock->next;
        if (sock->constate == SS_ZOMBIE) {
        } else if (sock->constate == SS_DEAD) {
            nukesock(sock);
            dead_socks--;
        }
    }
    if (quitdone && !hsock) quit_flag = 1;
}

static void queue_socket_line(Sock *sock, const conString *line, int offset,
    attr_t attr)
{
    String *new;
    (new = Stringnew(NULL, line->len - offset, 0))->links++;
    SStringocat(new, line, offset);
    new->attrs |= attr;
    gettime(&new->time);
    sock->time[SOCK_RECV] = new->time;
    new->attrs &= ~F_GAG; /* in case gagged line was passed via fake_recv() */
    if (!sock->queue.list.head)
	socks_with_lines++;
    enqueue(&sock->queue, new);
}

static void dc(Sock *s)
{
    String *buffer = Stringnew(NULL, -1, 0);
    Sock *oldxsock = xsock;
    xsock = s;
    flushxsock();
    Sprintf(buffer, "%% Connection to %s closed.", s->world->name);
    world_output(s->world, CS(buffer));
    if (xsock != fsock) oputline(CS(buffer));
    zombiesock(xsock);
    xsock = oldxsock;
}

/* disconnect a socket */
struct Value *handle_dc_command(String *args, int offset)
{
    Sock *s;

    if (!(args->len - offset)) {
        if (!xsock) {
            eprintf("no current socket");
            return shareval(val_zero);
        }
	dc(xsock);
    } else if (cstrcmp(args->data + offset, "-all") == 0) {
        for (s = hsock; s; s = s->next)
	    if (s->constate < SS_DEAD)
		dc(s);
    } else {
        if ((s = find_sock(args->data + offset)) && (s->constate < SS_DEAD)) {
	    dc(s);
        } else {
            eprintf("Not connected to %s", args->data + offset);
            return shareval(val_zero);
        }
    }
    return shareval(val_one);
}

static int socklinescmp(const void *a, const void *b) {
    return (*(Sock**)a)->world->screen->nnew -
	   (*(Sock**)b)->world->screen->nnew;
}

static int sockidlecmp(const void *a, const void *b) {
    return tvcmp(&(*(Sock**)b)->time[SOCK_RECV],
	         &(*(Sock**)a)->time[SOCK_RECV]);
}

static int socknamecmp(const void *a, const void *b) {
    return nullcstrcmp((*(Sock**)a)->world->name, (*(Sock**)b)->world->name);
}

static int socktypecmp(const void *a, const void *b) {
    return nullcstrcmp((*(Sock**)a)->world->type, (*(Sock**)b)->world->type);
}

static int sockhostcmp(const void *a, const void *b) {
    return nullcstrcmp((*(Sock**)a)->world->host, (*(Sock**)b)->world->host);
}

static int sockportcmp(const void *a, const void *b) {
    return nullcstrcmp((*(Sock**)a)->world->port, (*(Sock**)b)->world->port);
}

static int sockcharcmp(const void *a, const void *b) {
    return nullcstrcmp((*(Sock**)a)->world->character,
		       (*(Sock**)b)->world->character);
}

/* display list of open sockets and their state. */
struct Value *handle_listsockets_command(String *args, int offset)
{
    Sock *sock;
    Vector socks = vector_init(32);
    char idlebuf[16], linebuf[16], addrbuf[64], state;
    const char *ptr;
    time_t now;
    int t, n, opt, i, nnew, nold;
    int error = 0, shortflag = FALSE, mflag = matching, numeric = 0;
    Pattern pat_name, pat_type;
    int typewidth = 11, namewidth = 15, hostwidth = 26;
    int (*cmp)(const void *, const void *) = NULL;

    init_pattern_str(&pat_name, NULL);
    init_pattern_str(&pat_type, NULL);

    startopt(CS(args), "m:sT:nS:");
    while ((opt = nextopt(&ptr, NULL, NULL, &offset))) {
        switch(opt) {
        case 'm':
            if ((mflag = enum2int(ptr, 0, enum_match, "-m")) < 0)
                goto listsocket_error;
            break;
        case 's':
            shortflag = TRUE;
            break;
        case 'T':
            free_pattern(&pat_type);
            error += !init_pattern_str(&pat_type, ptr);
            break;
	case 'n':
	    numeric = 1;
	    break;
	case 'S':
	    n = strlen(ptr);
	    if (n == 0 || cstrncmp(ptr, "name", n) == 0)
		cmp = socknamecmp;
	    else if (cstrncmp(ptr, "lines", n) == 0)
		cmp = socklinescmp;
	    else if (cstrncmp(ptr, "idle", n) == 0)
		cmp = sockidlecmp;
	    else if (cstrncmp(ptr, "type", n) == 0)
		cmp = socktypecmp;
	    else if (cstrncmp(ptr, "host", n) == 0)
		cmp = sockhostcmp;
	    else if (cstrncmp(ptr, "port", n) == 0)
		cmp = sockportcmp;
	    else if (cstrncmp(ptr, "character", n) == 0)
		cmp = sockcharcmp;
	    else if (cstrncmp(ptr, "-", n) == 0)
		cmp = NULL;
	    else { eprintf("invalid sort criterion"); error++; }
	    break;
        default:
            goto listsocket_error;
        }
    }
    if (error) goto listsocket_error;
    init_pattern_mflag(&pat_type, mflag, 'T');
    Stringstriptrail(args);
    if (args->len > offset)
        error += !init_pattern(&pat_name, args->data + offset, mflag);
    if (error) goto listsocket_error;

    if (!hsock) {
        if (!shortflag) eprintf("Not connected to any sockets.");
        goto listsocket_error;
    }

    /* collect matching socks */
    for (sock = hsock; sock; sock = sock->next) {
        if (pat_type.str &&
            !patmatch(&pat_type, NULL,
		sock->world->type ? sock->world->type : ""))
            continue;
        if (args->len - offset && !patmatch(&pat_name, NULL, sock->world->name))
            continue;
	vector_add(&socks, sock);
    }

    if (cmp)
	vector_sort(&socks, cmp);

    if (numeric) {
	namewidth += 3;
	typewidth += 3;
	hostwidth = 20;
    }

    now = time(NULL);

    if (!shortflag)
        oprintf("    %8s %4s %-*s %-*s %-*s %s",
	    "LINES", "IDLE", typewidth, "TYPE", namewidth, "NAME",
	    hostwidth, "HOST", "PORT");
    for (i = 0; i < socks.size; i++) {
	sock = socks.ptrs[i];
        nnew = sock->world->screen->nnew;
        nold = sock->world->screen->nback - nnew;
        if (shortflag) {
            oputs(sock->world->name);
            continue;
        }
        if (sock == fsock)
            sprintf(linebuf, "%8s", "fg");
        else {
	    if (nold) {
		if (nold > 999)
		    sprintf(linebuf, "%2dk", nold / 1000);
		else
		    sprintf(linebuf, "%3d", nold);
		if (nnew > 9999)
		    sprintf(linebuf+3, "+%3dk", nnew / 1000);
		else
		    sprintf(linebuf+3, "+%4d", nnew);
	    } else {
		if (nnew > 99999)
		    sprintf(linebuf, "%7dk", nnew / 1000);
		else
		    sprintf(linebuf, "%8d", nnew);
	    }
	}
        t = now - sock->time[SOCK_RECV].tv_sec;
        if (t < (60))
            sprintf(idlebuf, "%3ds", t);
        else if ((t /= 60) < 60)
            sprintf(idlebuf, "%3dm", t);
        else if ((t /= 60) < 24)
            sprintf(idlebuf, "%3dh", t);
        else if ((t /= 24) < 1000)
            sprintf(idlebuf, "%3dd", t);
        else
            sprintf(idlebuf, "long");

	state =
	    sock->constate < SS_CONNECTED ? '?' :
            sock->constate >= SS_ZOMBIE ? '!' :
	    sock->constate == SS_OPEN ? 'O' :
	    sock->constate == SS_CONNECTED && sock->fsastate == TN_SB ? 'S' :
	    sock->constate == SS_CONNECTED && tfq_conn_cipher(sock->fd) ? 'X' :
	    sock->constate == SS_CONNECTED ? 'C' :
	    '#' /* shouldn't happen */;
	if (sock->flags & SOCKCOMPRESS)
	    state = lcase(state);
	*addrbuf = '\0';
	if (numeric && sock->fd >= 0 && sock->constate == SS_CONNECTED)
	    snprintf(addrbuf, sizeof(addrbuf), "%-20.40s %d",
		tfq_conn_address(sock->fd), tfq_conn_port(sock->fd));
	else if (!numeric && sock->host)
	    snprintf(addrbuf, sizeof(addrbuf), "%-*.*s %.6s",
		hostwidth, hostwidth, sock->host, sock->port);
        oprintf("%c%c%c"
	    " %s %s %-*.*s %-*.*s %s",
            (sock == xsock ? '*' : ' '),
	    state,
	    (sock->flags & SOCKPROXY ? 'P' : ' '),
            linebuf, idlebuf,
            typewidth, typewidth, sock->world->type,
	    namewidth, namewidth, sock->world->name,
	    addrbuf);
    }

listsocket_error:
    free_pattern(&pat_name);
    free_pattern(&pat_type);

    return newint(socks.size);
}

int handle_send_function(conString *string, const char *world,
    const char *flags)
{
    const char *p;
    int result = 0, eol_flag = 1, hook_flag = 0;
    Sock *old_xsock = xsock;

    for (p = flags; *p; p++) {
	switch (*p) {
	case 'o': /* for backward compatability */
	    break;
	case '1': case 'n': /* for backward compatability */
	    eol_flag = 1; break;
	case 'u': /* fall through */
	case '0': case 'f': /* for backward compatability */
	    eol_flag = 0; break;
	case 'h':
	    hook_flag = 1; break;
	default:
	    eprintf("invalid flag %c", *p);
	    return 0;
	}
    }

    xsock = (!world || !*world) ? xsock : find_sock(world);
    if (!hook_flag || !do_hook(H_SEND, NULL, "%S", string))
	result = send_line(string->data, string->len, eol_flag);
    xsock = old_xsock;
    return result;
}

int handle_fake_recv_function(conString *string, const char *world,
    const char *flags)
{
    Sock *sock;
    int raw = 0;
    const char *p;

    for (p = flags; *p; p++) {
	switch (*p) {
	case 'r': raw = 1; break;
	default:
	    eprintf("invalid flag %c", *p);
	    return 0;
	}
    }

    sock = (!world || !*world) ? xsock : find_sock(world);
    if (!sock ||
	sock->constate <= SS_CONNECTING || sock->constate >= SS_ZOMBIE)
    {
        eprintf("no open world %s", world ? world : "");
	return 0;
    }
    if (raw) {
	Sock *old_xsock = xsock;
	xsock = sock;
	handle_socket_input(string->data, string->len);
	xsock = old_xsock;
    } else
	queue_socket_line(sock, string, 0, 0);
    return 1;
}


/* tramsmit text to current socket */
static int transmit(const char *str, unsigned int numtowrite)
{
    if (!xsock || xsock->constate != SS_CONNECTED)
        return 0;
    if (tfq_write(xsock->fd, str, numtowrite) < 0) {
	const char *why = tfq_conn_error(xsock->fd);
	flushxsock();
	zombiesock(xsock); /* before hook, so state is correct */
	DISCON(xsock->world->name, "send", why && *why ? why : "write failed");
	return 0;
    }
    gettime(&xsock->time[SOCK_SEND]);
    return 1;
}

/* send_line
 * Send a line to the server on the current socket.  If there is a prompt
 * associated with the current socket, clear it.
 * RFCs 854 and 1123 technically forbid sending 8-bit data in non-BINARY mode;
 * but if the user types it, we send it regardless of BINARY mode, and trust
 * the user to know what he's doing.  Some servers accept it, some strip the
 * high bit, some ignore the characters.
 */
int send_line(const char *src, unsigned int len, int eol_flag)
{
    int max;
    int i = 0, j = 0;
    static char *buf = NULL;
    static int buflen = 0;

    if (!xsock ||
	(xsock->constate != SS_CONNECTED && !(xsock->flags & SOCKECHO)))
    {
        eprintf("Not connected.");
        return 0;
    }

    if (xsock && xsock->prompt) {
        /* Not the same as unprompt(): we keep attrs, and delete buffer. */
	if (!(xsock->flags & SOCKPROMPT)) {
	    /* Prompt was implicit, so there's still a copy in xsock->buffer */
	    Stringtrunc(xsock->buffer, 0);
	} else {
	    /* Prompt was explicit, so anything in xsock->buffer is an
	     * unrelated partial line that we must keep. */
	}
        conStringfree(xsock->prompt);
        xsock->prompt = NULL;
        xsock->prepromptattrs = 0;
    }

    if (secho) {
	String *str = Stringnew(NULL, 0, 0);
	Sprintf(str, "%S%.*s%A", sprefix, len, src, getattrvar(VAR_secho_attr));
	world_output(xsock->world, CS(str));
    }

    max = 2 * len + 3;
    if (buflen < max) {
        buf = XREALLOC(buf, buflen = max);
    }
    while (j < len) {
        long cp;
        int n;
        if (utf8mode && (src[j] & 0x80) &&
            (n = u8_decode(src + j, len - j, &cp)) > 1 && cp >= 0)
        {
            /* A UTF-8 character goes whole: its bytes may include 0x80,
             * which on its own stands for '\0'.  (UTF-8 has no 0xFF, so
             * no IAC to double.) */
            memcpy(buf + i, src + j, n);
            i += n, j += n;
            continue;
        }
        if (xsock->flags & SOCKTELNET && src[j] == TN_IAC)
            buf[i++] = TN_IAC;    /* double IAC */
        buf[i] = unmapchar(src[j]);
        i++, j++;
    }

    if (eol_flag) {
        /* In telnet NVT mode, append CR LF; in telnet BINARY mode,
         * append LF, CR, or CR LF, according to variable.
         */
        if (!TELOPT(xsock, us, TN_BINARY) || binary_eol != EOL_LF)
            buf[i++] = '\r';
        if (!TELOPT(xsock, us, TN_BINARY) || binary_eol != EOL_CR)
            buf[i++] = '\n';
    }

    if (xsock->flags & SOCKECHO)
	handle_socket_input(buf, i);
    if (xsock->constate == SS_CONNECTED)
	return transmit(buf, i);
    return 1;
}

static void handle_queued_lines(void);

/* Run triggers on the lines received and show them.  Whatever this runs, the
 * server has started: see from_server. */
static void handle_socket_lines(void)
{
    from_server++;
    handle_queued_lines();
    from_server--;
}

static void handle_queued_lines(void)
{
    static int depth = 0;
    conString *line;
    int is_prompt;

    if (depth) return;	/* don't recurse */
    if (!(line = dequeue(&xsock->queue)))
	return;
    depth++;
    do {
	if (!xsock->queue.list.head) /* just dequeued the last line */
	    socks_with_lines--;

	if (line->attrs & (F_TFPROMPT)) {
	    incoming_text = (String *)line;
	    handle_prompt(incoming_text, 0, TRUE);
	    continue;
	}

	incoming_text = decode_ansi(line->data, xsock->attrs, emulation,
	    &xsock->attrs);
	incoming_text->time = line->time;
	is_prompt = line->attrs & F_SERVPROMPT;
	conStringfree(line);
	incoming_text->links++;

	if (is_prompt) {
	    if (do_hook(H_PROMPT, NULL, "%S", incoming_text)) {
		Stringfree(incoming_text);
	    } else {
		handle_prompt(incoming_text, 0, TRUE);
	    }

	} else {
	    if (borg || hilite || gag) {
		if (find_and_run_matches(NULL, -1, &incoming_text, xworld(),
		    TRUE, 0))
		{
		    if (xsock != fsock)
			do_hook(H_BGTRIG, "%% Trigger in world %s", "%s %S",
			    xsock->world->name, incoming_text);
		}
	    }

	    if (is_bamf(incoming_text->data) || is_quiet(incoming_text->data) ||
		is_watchdog(xsock->world->history, incoming_text) ||
		is_watchname(xsock->world->history, incoming_text))
	    {
		incoming_text->attrs |= F_GAG;
	    }

	    world_output(xsock->world, CS(incoming_text));
	    Stringfree(incoming_text);
	}
    } while ((line = dequeue(&xsock->queue)));
    depth--;

    /* We just emptied the queue; there may be a partial line pending */
    test_prompt();
}

/* log, record, and display line as if it came from sock */
void world_output(World *world, conString *line)
{
    Sock *saved_xsock = xsock;
    xsock = world ? world->sock : NULL;
    line->links++;
    recordline(world->history, line);
    record_global(line);
    if (world->sock && (world->sock->constate < SS_DEAD) &&
	!(gag && (line->attrs & F_GAG)))
    {
        if (world->sock == fsock) {
            screenout(line);
        } else {
	    static int preactivity_depth = 0; /* avoid recursion */
	    /* line was already tested for gag, so it WILL print */
	    if (!preactivity_depth && !world->screen->active) {
		preactivity_depth++;
                do_hook(H_PREACTIVITY, NULL, "%s", world->name);
		preactivity_depth--;
	    }
            enscreen(world->screen, line); /* ignores preactivity_depth */
            if (!preactivity_depth) {
		if (!world->screen->active && !(line->attrs & F_NOACTIVITY)) {
		    world->screen->active = 1;
		    ++active_count;
		    update_status_field(NULL, STAT_ACTIVE);
#if TF_QT
		    /* every world has its own tab, which shows new text
		     * itself: run the user's ACTIVITY hooks, without tf's
		     * message */
		    do_hook(H_ACTIVITY, NULL, "%s", world->name);
#else
		    do_hook(H_ACTIVITY, "%% Activity in world %s", "%s",
			world->name);
#endif
		}
		do_hook(H_BGTEXT, NULL, "%s", world->name);
            }
        }
    }
    conStringfree(line);
    xsock = saved_xsock;
}

/* get the prompt for the fg sock */
conString *fgprompt(void)
{
    return (fsock) ? fsock->prompt : NULL;
}

int tog_lp(Var *var)
{
    if (!fsock) {
        /* do nothing */
    } else if (lpflag) {
        if (!fsock->queue.list.head && fsock->buffer->len) {
            fsock->prompt = CS(decode_ansi(fsock->buffer->data, fsock->attrs,
                emulation, &fsock->attrs));
            fsock->prompt->links++;
            set_refresh_pending(REF_PHYSICAL);
        }
    } else {
        if (fsock->prompt && !(fsock->flags & SOCKPROMPT)) {
            unprompt(fsock);
            set_refresh_pending(REF_PHYSICAL);
        }
    }
    return 1;
}

int handle_prompt_func(conString *str)
{
    if (xsock)
	queue_socket_line(xsock, str, 0, F_TFPROMPT);
    return !!xsock;
}

static void handle_prompt(String *str, int offset, int confirmed)
{
    runall(1, xsock->world);	/* run prompted processes */
    if (xsock->prompt) {
        unprompt(xsock);
    }
    assert(str->links == 1);
    xsock->prompt = CS(str);
    /* Old versions did trigger checking here.  Removing it breaks
     * compatibility, but I doubt many users will care.  Leaving
     * it in would not be right for /prompt.
     */
    show_prompt(xsock);
    if (confirmed) xsock->flags |= SOCKPROMPT;
    else xsock->flags &= ~SOCKPROMPT;
    xsock->numquiet = 0;
}

static void handle_implicit_prompt(void)
{
    String *new;

    xsock->prompt_timeout = tvzero;
    if (xsock->constate >= SS_ZOMBIE) return;	/* its buffer is gone */
    xsock->prepromptattrs = xsock->attrs; /* save attrs for unprompt() */

    new = decode_ansi(xsock->buffer->data, xsock->attrs, emulation,
	&xsock->attrs);
    new->links++;

    handle_prompt(new, 0, FALSE);
}

static void show_prompt(Sock *sock)
{
#if TF_QT
    tfq_emit(sock->world->name, sock->prompt, 1);
#else
    if (sock == fsock) update_prompt(sock->prompt, 1);
#endif
}

/* undo the effects of a false prompt */
static void unprompt(Sock *sock)
{
    if (!sock || !sock->prompt || !(sock->flags & SOCKPROMPT)) return;
    sock->attrs = sock->prepromptattrs;  /* restore original attrs */
    conStringfree(sock->prompt);
    sock->prompt = NULL;
    sock->prepromptattrs = 0;
    show_prompt(sock);
}

static void schedule_prompt(Sock *sock)
{
    if (prompt_timeout.tv_sec == 0 ||
	tvcmp(&sock->prompt_timeout, &prompt_timeout) < 0)
    {
	prompt_timeout = sock->prompt_timeout;
    }
}

static void test_prompt(void)
{
    if (xsock->constate >= SS_ZOMBIE) return;	/* its buffer is gone */
    if (lpflag && !xsock->queue.list.head && xsock->buffer->len) {
	int taken;
	from_server++;
	taken = do_hook(H_PROMPT, NULL, "%S", xsock->buffer);
	from_server--;
	if (taken) {
	    /* The hook took care of the unterminated line. */
	    if (xsock->constate < SS_ZOMBIE)	/* the hook may disconnect */
		Stringtrunc(xsock->buffer, 0);
	} else if (lpflag) {
	    /* Wait for prompt_wait before treating unterm'd line as prompt. */
	    struct timeval now;
	    gettime(&now);
	    tvadd(&xsock->prompt_timeout, &now, &prompt_wait);
	    schedule_prompt(xsock);
	}
    }
}

static void telnet_subnegotiation(void)
{
    char *p;
    int ttype;
    /* The MUD Terminal Type Standard: the client, a terminal type, then
     * "MTTS" and what we support (ANSI 1 + UTF-8 4 + 256 colours 8 +
     * truecolour 256 + SSL 2048), repeated to end the list.  Not XTERM:
     * that promises cursor movement and mouse tracking. */
    static conString enum_ttype[] = {
#if TF_QT
        STRING_LITERAL("QTFUGUE"),
#else
        STRING_LITERAL("TINYFUGUE"),
#endif
        STRING_LITERAL("ANSI-256COLOR"),
        STRING_LITERAL("MTTS 2317"),
        STRING_NULL };

    telnet_debug("recv", xsock->subbuffer->data, xsock->subbuffer->len);
    Stringtrunc(xsock->subbuffer, xsock->subbuffer->len - 2);
    p = xsock->subbuffer->data + 2;
    switch (*p) {
    case TN_TTYPE:
	if (!TELOPT(xsock, us, *p)) {
	    no_reply("option was not agreed on");
	    break;
	}
        if (*++p != '\01' || xsock->subbuffer->len != 4) {
	    no_reply("invalid syntax");
	    break;
	}
        Sprintf(telbuf, "%c%c%c%c", TN_IAC, TN_SB, TN_TTYPE, '\0');
        ttype = ++xsock->ttype;
        if (!enum_ttype[ttype].data) { ttype--; xsock->ttype = -1; }
        SStringcat(telbuf, &enum_ttype[ttype]);
        Sappendf(telbuf, "%c%c", TN_IAC, TN_SE);
        telnet_send(telbuf);
        break;
    case TN_COMPRESS:
    case TN_COMPRESS2:
	if (!TELOPT(xsock, them, *p)) {
	    no_reply("option was not agreed on");
	    break;
	}
	xsock->flags |= SOCKCOMPRESS;
	break;
    default:
	no_reply("unknown option");
        break;
    }
    if (xsock->constate < SS_ZOMBIE)	/* telnet_send() may have failed */
	Stringtrunc(xsock->subbuffer, 0);
}

static void f_telnet_recv(int cmd, int opt)
{
    if (telopt) {
        char buf[4];
        sprintf(buf, "%c%c%c", TN_IAC, cmd, opt);
        telnet_debug("recv", buf,
            (cmd==(UCHAR)TN_DO || cmd==(UCHAR)TN_DONT ||
             cmd==(UCHAR)TN_WILL || cmd==(UCHAR)TN_WONT) ?
             3 : 2);
    }
}

#if HAVE_MCCP
static z_stream *new_zstream(void)
{
    z_stream *zstream;
    if (!(zstream = MALLOC(sizeof(z_stream))))
	return NULL;
    memset(zstream, 0, sizeof(*zstream));
    zstream->zalloc = Z_NULL;
    zstream->zfree = Z_NULL;
    zstream->opaque = Z_NULL;
    if (inflateInit(zstream) == Z_OK)
	return zstream;
    if (zstream->msg)
	eprintf("unable to start compressed stream: %s", zstream->msg);
    FREE(zstream);
    return NULL;
}
#endif /* HAVE_MCCP */

/* handle input from current socket */
static int handle_socket_input(const char *simbuffer, int simlen)
{
    char rawchar, localchar, inbuffer[4096];
    const char *buffer, *place;
#if HAVE_MCCP
    char outbuffer[4096];
    const char *why;
#endif
    int count, n, received = 0;

    if (xsock->constate <= SS_CONNECTING || xsock->constate >= SS_ZOMBIE)
	return 0;

    if (xsock->prompt && !(xsock->flags & SOCKPROMPT)) {
        /* We assumed last text was a prompt, but now we have more text, so
         * we now assume that they are both part of the same long line.  (If
         * we're wrong, the previous prompt appears as output.  But if we did
         * the opposite, a real begining of a line would never appear in the
         * output window; that would be a worse mistake.)
	 * Note that a terminated (EOR or GOAHEAD) prompt will NOT be cleared
	 * when new text arrives (it will only be cleared when there is a new
	 * prompt).
         */
        unprompt(xsock);
    }
    xsock->prompt_timeout = tvzero;

    do {  /* while there are more data to be processed */
	if (simbuffer) {
	    buffer = simbuffer;
	    count = simlen;
	} else {
#if HAVE_MCCP
	    if (xsock->zstream && xsock->zstream->avail_in) {
		count = 0;  /* no reading */
	    } else
#endif
	    {
		/* We could loop while (count < 0 && errno == EINTR), but if we
		 * got here because of a mistake in the active fdset and there
		 * is really nothing to read, the loop would be unbreakable. */
		count = tfq_read(xsock->fd, inbuffer, sizeof(inbuffer));
		if (count == 0 && tfq_conn_state(xsock->fd) != TFQ_CLOSED)
		    break;  /* everything buffered has been processed */
		if (count == 0) {
		    /* closed: by the peer (no error), or by an error */
		    const char *why = tfq_conn_error(xsock->fd);
		    if (xsock->buffer->len) {
			queue_socket_line(xsock, CS(xsock->buffer), 0, 0);
			Stringtrunc(xsock->buffer, 0);
		    }
		    flushxsock();
		    zombiesock(xsock); /* before hook, so constate is correct */
		    if (why && *why)
			DISCON(xsock->world->name, "recv", why);
		    else
			do_hook(H_DISCONNECT,
			    "%% Connection to %s closed by foreign host.",
			    "%s", xsock->world->name);
		    return received;
		}
	    }
#if HAVE_MCCP
	    if (xsock->zstream) {
		int zret;
		if (count) {
		    xsock->zstream->next_in = (Bytef*)inbuffer;
		    xsock->zstream->avail_in = count;
		}
		xsock->zstream->next_out = (Bytef*)(buffer = outbuffer);
		xsock->zstream->avail_out = sizeof(outbuffer);
		zret = inflate(xsock->zstream, Z_PARTIAL_FLUSH);
		switch (zret) {
		case Z_OK:
		    count = (char*)xsock->zstream->next_out - outbuffer;
		    break;
		case Z_STREAM_END:
		    /* handle stuff inflated before stream end */
		    count = (char*)xsock->zstream->next_out - outbuffer;
		    received += handle_socket_input(outbuffer, count);
		    if (xsock->constate >= SS_ZOMBIE)
			return received;	/* zstream is gone */
		    /* prepare to handle noncompressed stuff after stream end */
		    buffer = (char*)xsock->zstream->next_in;
		    count = xsock->zstream->avail_in;
		    /* clean up zstream */
		    inflateEnd(xsock->zstream);
		    FREE(xsock->zstream);
		    xsock->zstream = NULL;
		    xsock->flags &= ~SOCKCOMPRESS;
		    break;
		default:
		    /* zombiesock() frees zstream, but msg is a constant */
		    why = xsock->zstream->msg;
		    flushxsock();
		    zombiesock(xsock); /* before hook, so constate is correct */
		    DISCON(xsock->world->name, "inflate",
			why ? why : "unknown");
		    return received;
		}
	    } else
#endif
		buffer = inbuffer;
	}

	/* Stop if a reply couldn't be sent: that frees xsock's buffers. */
        for (place = buffer; place - buffer < count &&
	    xsock->constate < SS_ZOMBIE; place++)
	{

            /* We always accept 8-bit data, even though RFCs 854 and 1123
             * say server shouldn't transmit it unless in BINARY mode: it is
             * UTF-8 (or Latin-1), and the GUI decodes it.
             */
            rawchar = *place;
            localchar = localize(rawchar);

            /* Telnet processing
             * If we're not sure yet whether server speaks telnet protocol,
             * we still accept it, but if an invalid telnet command arrives,
             * we leave it alone and disable telnet processing.
             */
            if (xsock->fsastate == TN_IAC &&
                xsock->flags & (SOCKTELNET | SOCKMAYTELNET))
            {
                int valid = 0;
                switch (xsock->fsastate = rawchar) {
                case TN_GA: case TN_EOR:
                    /* This is definitely a prompt. */
                    telnet_recv(rawchar, 0);
		    queue_socket_line(xsock, CS(xsock->buffer), 0, F_SERVPROMPT);
		    Stringtrunc(xsock->buffer, 0);
                    break;
                case TN_SB:
		    if (!(xsock->flags & SOCKTELNET)) {
			/* Telnet subnegotiation can't happen without a
			 * previous telnet option negotation, so treat the
			 * IAC SB as non-telnet, and disable telnet. */
			xsock->flags &= ~SOCKMAYTELNET;
			place--;
			rawchar = xsock->fsastate;
			goto non_telnet;
		    }
                    Sprintf(xsock->subbuffer, "%c%c", TN_IAC, TN_SB);
                    xsock->substate = '\0';
                    break;
                case TN_WILL: case TN_WONT:
                case TN_DO:   case TN_DONT:
                    /* just change state */
                    break;
                case TN_IAC:
                    Stringadd(xsock->buffer, localchar);  /* literal IAC */
                    xsock->fsastate = '\0';
                    break;

                case TN_NOP:
                case TN_DATA_MARK:
                case TN_BRK:
                case TN_IP:
                case TN_AO:
                case TN_AYT:
                case TN_EC:
                case TN_EL:
                    valid = 1;
		    /* Unsupported. */
		    /* FALLTHROUGH */
                default:
                    if (xsock->flags & SOCKTELNET ||
                        (xsock->flags & SOCKMAYTELNET && valid))
                    {
                        /* unsupported or invalid telnet command */
                        telnet_recv(rawchar, 0);
                        xsock->fsastate = '\0';
                        break;
                    }
                    /* Invalid telnet command, and telnet protocol hasn't been
                     * established, so treat the IAC and rawchar as non-telnet,
                     * and disable telnet. */
                    xsock->flags &= ~SOCKMAYTELNET;
                    place--;
                    rawchar = xsock->fsastate;
                    goto non_telnet;
                }

                if (!(xsock->flags & SOCKTELNET)) {
                    /* We now know server groks TELNET */
                    xsock->flags |= SOCKTELNET;
                    preferred_telnet_options();
                }
                continue;  /* avoid non-telnet processing */

            } else if (xsock->fsastate == TN_SB) {
		if (xsock->subbuffer->len > 255) {
		    /* It shouldn't take this long; server is broken.  Abort. */
		    SStringcat(xsock->buffer, CS(xsock->subbuffer));
		    Stringtrunc(xsock->subbuffer, 0);
		} else if (xsock->substate == TN_IAC) {
                    if (rawchar == TN_SE) {
			Sappendf(xsock->subbuffer, "%c%c", TN_IAC, TN_SE);
                        xsock->fsastate = '\0';
                        telnet_subnegotiation();
                    } else {
                        Stringadd(xsock->subbuffer, rawchar);
                        xsock->substate = '\0';
                    }
                } else if (rawchar == TN_IAC) {
                    xsock->substate = TN_IAC;
                } else {
                    Stringadd(xsock->subbuffer, rawchar);
                    xsock->substate = '\0';
#if HAVE_MCCP /* hack for broken MCCPv1 subnegotiation */
		    if (xsock->subbuffer->len == 5 &&
			memcmp(xsock->subbuffer->data, mccp1_subneg, 5) == 0)
		    {
			xsock->fsastate = '\0';
			telnet_subnegotiation();
		    }
#endif
                }
#if HAVE_MCCP
		if (xsock->constate < SS_ZOMBIE &&
		    xsock->flags & SOCKCOMPRESS && !xsock->zstream)
		{
		    /* compression was just enabled. */
		    xsock->zstream = new_zstream();
		    if (!xsock->zstream) {
			zombiesock(xsock);
		    } else {
			xsock->zstream->next_in = (Bytef*)++place;
			xsock->zstream->avail_in = count - (place - buffer);
			/* simbuffer won't exist when we next inflate */
			if (simbuffer) xsock->zstream->avail_in = 0;
		    }
		    count = 0; /* abort the buffer scan */
		}
#endif
                continue;  /* avoid non-telnet processing */

            } else if (xsock->fsastate == TN_WILL) {
                xsock->fsastate = '\0';
                telnet_recv(TN_WILL, rawchar);
                if (TELOPT(xsock, them, rawchar)) { /* already there, ignore */
		    no_reply("option was already agreed on");
                    CLR_TELOPT(xsock, them_tog, rawchar);
                } else if (
#if HAVE_MCCP
		    (rawchar == TN_COMPRESS && mccp) ||
		    (rawchar == TN_COMPRESS2 && mccp) ||
#endif
                    rawchar == TN_ECHO ||
                    rawchar == TN_SEND_EOR ||
                    rawchar == TN_BINARY)              /* accept any of these */
                {
                    SET_TELOPT(xsock, them, rawchar);  /* set state */
                    if (TELOPT(xsock, them_tog, rawchar)) {/* we requested it */
                        CLR_TELOPT(xsock, them_tog, rawchar);  /* done */
                    } else {
                        DO(rawchar);  /* acknowledge their request */
                    }
                } else {
                    DONT(rawchar);    /* refuse their request */
                }
                continue;  /* avoid non-telnet processing */

            } else if (xsock->fsastate == TN_WONT) {
                xsock->fsastate = '\0';
                telnet_recv(TN_WONT, rawchar);
                if (!TELOPT(xsock, them, rawchar)) { /* already there, ignore */
		    no_reply("option was already agreed on");
                    CLR_TELOPT(xsock, them_tog, rawchar);
                } else {
                    CLR_TELOPT(xsock, them, rawchar);  /* set state */
                    if (TELOPT(xsock, them_tog, rawchar)) { /* we requested */
                        CLR_TELOPT(xsock, them_tog, rawchar);  /* done */
                    } else {
                        DONT(rawchar);  /* acknowledge their request */
                    }
                }
                continue;  /* avoid non-telnet processing */

            } else if (xsock->fsastate == TN_DO) {
                xsock->fsastate = '\0';
                telnet_recv(TN_DO, rawchar);
                if (TELOPT(xsock, us, rawchar)) { /* already there, ignore */
		    no_reply("option was already agreed on");
                    CLR_TELOPT(xsock, them_tog, rawchar);
                } else if (
                    rawchar == TN_NAWS ||
                    rawchar == TN_TTYPE ||
                    rawchar == TN_BINARY)
                {
                    SET_TELOPT(xsock, us, rawchar);  /* set state */
                    if (TELOPT(xsock, us_tog, rawchar)) { /* we requested it */
                        CLR_TELOPT(xsock, us_tog, rawchar);  /* done */
                    } else {
                        WILL(rawchar);  /* acknowledge their request */
                    }
                    if (rawchar == TN_NAWS) do_naws(xsock);
                } else {
                    WONT(rawchar);      /* refuse their request */
                }
                continue;  /* avoid non-telnet processing */

            } else if (xsock->fsastate == TN_DONT) {
                xsock->fsastate = '\0';
                telnet_recv(TN_DONT, rawchar);
                if (rawchar == TN_TTYPE)
                    xsock->ttype = -1;	/* MTTS: start the list again */
                if (!TELOPT(xsock, us, rawchar)) { /* already there, ignore */
		    no_reply("option was already agreed on");
                    CLR_TELOPT(xsock, us_tog, rawchar);
                } else {
                    CLR_TELOPT(xsock, us, rawchar);  /* set state */
                    if (TELOPT(xsock, us_tog, rawchar)) { /* we requested */
                        CLR_TELOPT(xsock, us_tog, rawchar);  /* done */
                    } else {
                        WONT(rawchar);  /* acknowledge their request */
                    }
                }
                continue;  /* avoid non-telnet processing */

            } else if (rawchar == TN_IAC &&
                xsock->flags & (SOCKTELNET | SOCKMAYTELNET))
            {
                xsock->fsastate = rawchar;
                continue;  /* avoid non-telnet processing */
            }

            /* non-telnet processing*/
non_telnet:
            if (rawchar == '\n') {
                /* Complete line received.  Queue it. */
                queue_socket_line(xsock, CS(xsock->buffer), 0, 0);
		Stringtrunc(xsock->buffer, 0);
                xsock->fsastate = rawchar;

            } else if (emulation == EMUL_DEBUG) {
                char c = rawchar & 0x7F;
                if (rawchar & 0x80)
                    Stringcat(xsock->buffer, "M-");
                if (is_print(c))
                    Stringadd(xsock->buffer, c);
                else {
                    Stringadd(xsock->buffer, '^');
                    Stringadd(xsock->buffer, CTRL(c));
                }
                xsock->fsastate = '\0';

            } else if (rawchar == '\r' || rawchar == '\0') {
                /* Ignore CR and NUL. */
                xsock->fsastate = rawchar;

            } else if (rawchar == '\b' && emulation >= EMUL_PRINT &&
                xsock->fsastate == '*')
	    {
		/* "*\b" is an LP editor prompt. */
		queue_socket_line(xsock, CS(xsock->buffer), 0, F_SERVPROMPT);
		Stringtrunc(xsock->buffer, 0);
                xsock->fsastate = '\0';
		/* other occurances of '\b' are handled by decode_ansi(), so
		 * ansi codes aren't clobbered before they're interpreted */

            } else {
                /* Normal character. */
                const char *end;
                Stringadd(xsock->buffer, localchar);
                end = ++place;
                /* Quickly skip characters that can't possibly be special. */
                while (end - buffer < count && is_text(*end) && *end != TN_IAC)
                    end++;
                Stringfncat(xsock->buffer, (char*)place, end - place);
                place = end - 1;
                xsock->fsastate = (*place == '*') ? '*' : '\0';
            }
        }

        /* See if anything arrived while we were parsing */

	received += count;

	if (xsock->constate >= SS_ZOMBIE)
	    return received;

#if HAVE_MCCP
	/* If there's still un-inflated stuff, we must process it before we
	 * exit this loop.
	 */
	if (!simbuffer && xsock->zstream && xsock->zstream->avail_in) {
	    n = xsock->zstream->avail_in;
	    continue;
	}
#endif

	if (simbuffer || received > SPAM) break; /* after uninflated check */

	n = (xsock->fd >= 0) ? tfq_bytes_available(xsock->fd) : 0;

	if (interrupted()) break;

    } while (n > 0);

    test_prompt();

    return received;
}


static int is_quiet(const char *str)
{
    if (!xsock->numquiet) return 0;
    if (!--xsock->numquiet) return 1;
    /* This should not be hard coded. */
    if ((strncmp("Use the WHO command", str, 19) == 0) ||
        (strcmp("### end of messages ###", str) == 0))
            xsock->numquiet = 0;
    return 1;
}

static int is_bamf(const char *str)
{
    smallstr name, host, port;
    STATIC_BUFFER(buffer);
    World *world;
    Sock *callingsock;  /* like find_and_run_matches(), we must restore xsock */

    callingsock = xsock;

    if (!bamf || restriction >= RESTRICT_WORLD) return 0;
    if (sscanf(str,
        "#### Please reconnect to %64[^ @]@%64s (%*64[^ )]) port %64s ####",
        name, host, port) != 3)
            return 0;

    Stringtrunc(buffer, 0);
    if (bamf == BAMF_UNTER) Stringadd(buffer, '@');
    Stringcat(buffer, name);
    if (!(world = find_world(buffer->data))) {
        if (bamf == BAMF_UNTER && xsock) {
            world = new_world(buffer->data, xsock->world->type,
		host, port, xsock->world->character, xsock->world->pass,
		xsock->world->mfile, WORLD_TEMP, xsock->world->myhost);
        } else {
            world = new_world(buffer->data,"",host,port,"","","",WORLD_TEMP,"");
        }
    }

    do_hook(H_BAMF, "%% Bamfing to %s", "%s", name);
    if (bamf == BAMF_UNTER && xsock) killsock(xsock);
    if (!opensock(world, CONN_AUTOLOGIN))
        eputs("% Connection through portal failed.");
    xsock = callingsock;
    return 1;
}

static void do_naws(Sock *sock)
{
    unsigned int width, height, i;
    UCHAR octet[4];
    Sock *old_xsock;

    width = (emulation != EMUL_RAW && wrapflag && wrapsize) ?
	wrapsize : columns;
    height = winlines() + !visual;

    Sprintf(telbuf, "%c%c%c", TN_IAC, TN_SB, TN_NAWS);
    octet[0] = (width >> 8);
    octet[1] = (width & 0xFF);
    octet[2] = (height >> 8);
    octet[3] = (height & 0xFF);
    for (i = 0; i < 4; i++) {
        if (octet[i] == (UCHAR)TN_IAC) Stringadd(telbuf, TN_IAC);
        Stringadd(telbuf, octet[i]);
    }
    Sappendf(telbuf, "%c%c", TN_IAC, TN_SE);

    old_xsock = xsock;;
    xsock = sock;
    telnet_send(telbuf);
    xsock = old_xsock;
}

static void telnet_debug(const char *dir, const char *str, int len)
{
    String *buffer;
    int state;

    if (telopt) {
        buffer = Stringnew(NULL, 0, 0);
        Sprintf(buffer, "%% %s:", dir);
	if (len == 0)
	    Stringcat(buffer, str);
	else {
	    for (state = 0; len; len--, str++) {
		if (*str == TN_IAC || state == TN_IAC || state == TN_SB ||
		    state == TN_WILL || state == TN_WONT ||
		    state == TN_DO || state == TN_DONT)
		{
		    if (telnet_label[(UCHAR)*str])
			Sappendf(buffer, " %s", telnet_label[(UCHAR)*str]);
		    else
			Sappendf(buffer, " %d", (unsigned int)*str);
		    state = *str;
		} else if (state == TN_TTYPE) {
		    if (*str == (char)0) {
			Stringcat(buffer, " IS \"");
			while (len--, str++, is_print(*str) && !(*str & 0x80))
			    Stringadd(buffer, *str);
			Stringadd(buffer, '\"');
			len++, str--;
		    } else if (*str == (char)1) {
			Stringcat(buffer, " SEND");
		    }
		    state = 0;
		} else {
		    Sappendf(buffer, " %u", (unsigned char)*str);
		    state = 0;
		}
	    }
	}
        nolog++;
        /* norecord++; */
        world_output(xsock->world, CS(buffer));
        /* norecord--; */
        nolog--;
    }
}

static void telnet_send(String *cmd)
{
    transmit(cmd->data, cmd->len);
    telnet_debug("sent", cmd->data, cmd->len);
}

int local_echo(int flag)
{
    if (flag < 0)
        return sockecho();
    if (!xsock || !(xsock->flags & SOCKTELNET))
        return 0;

    if (flag != sockecho()) {
        /* request a change */
        SET_TELOPT(xsock, them_tog, TN_ECHO);
        if (flag)
            DONT(TN_ECHO);
        else
            DO(TN_ECHO);
    }
    return 1;
}


void transmit_window_size(void)
{
    Sock *sock;

    for (sock = hsock; sock; sock = sock->next)
        if (TELOPT(sock, us, TN_NAWS))
            do_naws(sock);
}

static void preferred_telnet_options(void)
{
    SET_TELOPT(xsock, us_tog, TN_NAWS);
    WILL(TN_NAWS);
}

/* Find the named world (current world if name is blank) or print an error */
World *named_or_current_world(const char *name)
{
    World *world;
    if (!(world = (*name) ? find_world(name) : xworld())) {
	eprintf("No world %s", name);
    }
    return world;
}

const char *world_info(const char *worldname, const char *fieldname)
{
    World *world;
    const char *result;

    world = worldname ? find_world(worldname) : xworld();
    if (!world) return ""; /* not an error */

    if (!fieldname || strcmp("name", fieldname) == 0) {
        result = world->name;
    } else if (strcmp("type", fieldname) == 0) {
        result = world_type(world);
    } else if (strcmp("character", fieldname) == 0) {
        result = world_character(world);
    } else if (strcmp("password", fieldname) == 0) {
        result = world_pass(world);
    } else if (strcmp("host", fieldname) == 0) {
        result = worldname ? world->host : world->sock->host;
    } else if (strcmp("port", fieldname) == 0) {
        result = worldname ? world->port : world->sock->port;
    } else if (strcmp("mfile", fieldname) == 0) {
        result = world_mfile(world);
    } else if (strcmp("login", fieldname) == 0) {
        result = world->sock && world->sock->flags & SOCKLOGIN ? "1" : "0";
    } else if (strcmp("proxy", fieldname) == 0) {
        result = world->sock && world->sock->flags & SOCKPROXY ? "1" : "0";
    } else if (strcmp("src", fieldname) == 0) {
        result = worldname ? world->myhost : world->sock->myhost;
    } else if (strcmp("cipher", fieldname) == 0) {
	result = world->sock && world->sock->fd >= 0 ?
	    tfq_conn_cipher(world->sock->fd) : NULL;
    } else return NULL;
    return result ? result : "";
}

int is_open(const char *worldname)
{
    World *w;

    if (!worldname || !*worldname) {
        if (!xsock) return 0;
        w = xsock->world;
    } else if (!(w = find_world(worldname))) {
        return 0;
    }
    return (w->sock && (w->sock->constate >= SS_CONNECTED) &&
	(w->sock->constate < SS_ZOMBIE));
}

int is_connected(const char *worldname)
{
    World *w;

    if (!worldname || !*worldname) {
        if (!xsock) return 0;
        w = xsock->world;
    } else if (!(w = find_world(worldname))) {
        return 0;
    }
    return (w->sock && (w->sock->constate == SS_CONNECTED));
}

int nactive(const char *worldname)
{
    World *w;

    if (!worldname || !*worldname)
        return active_count;
    if (!(w = find_world(worldname)) || !w->sock)
        return 0;
    return w->screen->active ? w->screen->nnew : 0;
}

