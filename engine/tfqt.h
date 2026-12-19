/*************************************************************************
 *  QtFugue - TinyFugue's engine with a Qt user interface
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.  See the file "COPYING".
 ************************************************************************/

/* tfqt.h - the interface between TinyFugue's C engine and the Qt side.
 *
 * The engine runs in a thread of its own.  Every function here is called on
 * that thread, and is implemented in C++ (src/engine/engine.cpp).  The Qt
 * side owns the sockets (QTcpSocket/QSslSocket), so the engine needs no
 * system socket API and builds the same on Linux, macOS and Windows.
 *
 * The terminal program has the functions it needs of these in
 * text/frontend.c.
 */

#ifndef TFQT_H
#define TFQT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- engine entry point (main.c) ---- */
int tf_main(int argc, char **argv);

/* ---- connections ----
 * A connection is named by a small integer id >= 0.  tfq_open() starts
 * resolving and connecting in the background; the engine learns the outcome
 * from tfq_conn_state() after tfq_wait() returns.
 */
enum tfq_state {
    TFQ_CONNECTING = 0,	/* name lookup or connect in progress */
    TFQ_CONNECTED  = 1,	/* open (and, for SSL, handshake done) */
    TFQ_FAILED     = 2,	/* connect failed; tfq_conn_error() says why */
    TFQ_CLOSED     = 3	/* open connection closed by the peer or an error */
};

/* world: the world's name, for its certificate setting (verified or not).
 * myhost: the local address to connect from, or NULL.  Returns -1 if it
 * can't start; tfq_conn_error(-1) says why. */
int  tfq_open(const char *host, const char *port, int ssl, const char *world,
    const char *myhost);
void tfq_close(int id);
int  tfq_conn_state(int id);
const char *tfq_conn_error(int id);	/* valid until the next call */
const char *tfq_conn_cipher(int id);	/* SSL cipher name, or NULL */
int  tfq_bytes_available(int id);	/* buffered, unread bytes */
int  tfq_read(int id, char *buf, int size);	/* returns bytes read, >= 0 */
int  tfq_write(int id, const char *buf, int len); /* bytes queued, or -1 */
const char *tfq_conn_address(int id);	/* numeric peer address, or "" */
int  tfq_conn_port(int id);		/* numeric peer port, or 0 */
void tfq_set_keepalive(int id, int on);

/* QtFugue's character and password for <world>, if it keeps them (empty
 * strings for none): returns 0 when it doesn't, and the world's own are
 * used.  The strings stay valid until the next call. */
int  tfq_credentials(const char *world, const char **character, const char **pass);

/* ---- waiting ----
 * Run the engine thread's Qt event loop until something the engine cares
 * about happens (socket activity, user input) or the timeout passes.
 * timeout_us < 0 means no timeout.  Returns nonzero if woken by an event.
 */
int  tfq_wait(long timeout_us);

/* ---- user input ----
 * Lines from the GUI.  tfq_next_input() hands over the oldest one:
 * *world is the tab's world name ("" for tf's own tab), *kind what it is.
 * Returns 0 if none.  The strings stay valid until the next call.
 */
enum tfq_input_kind {
    TFQ_INPUT_TYPED      = 0,	/* typed in <world>'s tab: runs with it foreground */
    TFQ_INPUT_COMMAND    = 1,	/* the GUI's own command: the foreground stays */
    TFQ_INPUT_FOREGROUND = 2	/* <world>'s tab is now shown (no line) */
};
int  tfq_next_input(const char **world, const char **line, int *kind);
int  tfq_input_pending(void);
/* keyboard.c: put a GUI line into tf's input buffer, as if typed + Enter */
void tfq_submit_line(const char *line, int len);
/* socket.c: make <world> the foreground world ("" = no world) */
void tfq_set_fg(const char *world);

/* ---- output ----
 * One logical line for <world> ("" = tf's own screen).  text is len bytes,
 * not NUL-terminated; attrs[i] is the effective attribute of text[i], or
 * attrs is NULL and lineattr applies to every byte.  Attributes use tf's
 * attr_t bits (attrbits.h), with F_HILITE already resolved; a colour
 * number of 256 or more is xterm_color_rgb()'s (xterm.h).
 */
void tfq_line(const char *world, const char *text, int len,
    const uint64_t *attrs, uint64_t lineattr);
void tfq_prompt(const char *world, const char *text, int len,
    const uint64_t *attrs, uint64_t lineattr);
void tfq_bell(void);
/* Row <row> of tf's status line, which has <rows> rows (0, with row -1:
 * none).  Sent when it changes; attrs as for tfq_line. */
void tfq_status(int row, int rows, const char *text, int len, const uint64_t *attrs);

#if !TF_QT
/* tf's library, from where the program is: beside it, as it is built, or in
 * ../share/qtfugue, as it is installed.  NULL: where it was to be installed. */
const char *find_libdir(void);
#endif

/* ---- /play ----
 * Start <name>, a file of the user's sounds folder, at <volume> percent, and
 * don't wait for it.  The caller has checked that it names no other folder.
 * Returns 1, or 0 if it is known that it can't be played. */
int  tfq_play(const char *name, int volume);
void tfq_stop_sounds(void);

/* ---- /sh (QtFugue only) ----
 * Run <cmd> with the system's shell and pass each line of its output to
 * tfq_shell_line().  Returns its exit status, or -1 if it didn't start,
 * crashed, or was stopped (tfq_shell_error() says why). */
int  tfq_shell(const char *cmd);
/* Open a terminal window running <shell> (NULL: the user's own), and don't
 * wait for it.  Returns 0 if that worked, else -1. */
int  tfq_terminal(const char *shell);
const char *tfq_shell_error(void);	/* "" if there was none */
/* signals.c: one line of a command's output, NUL-terminated */
void tfq_shell_line(const char *line);

/* world events */
enum tfq_world_event {
    TFQ_WORLD_CONNECTING   = 0,
    TFQ_WORLD_CONNECTED    = 1,
    TFQ_WORLD_DISCONNECTED = 2,
    TFQ_WORLD_FOREGROUND   = 3,	/* tf made this world the foreground */
    TFQ_WORLD_DEFINED      = 4,	/* /addworld added or changed it */
    TFQ_WORLD_UNDEFINED    = 5	/* /unworld removed it */
};
void tfq_world_event(const char *world, int event);

/* screen width in columns, for wrapping hints and NAWS */
int  tfq_columns(void);
/* the process id, and the computer's name (into buf, size bytes): Qt's,
 * the same everywhere */
long tfq_pid(void);
/* whether char() makes UTF-8 of codes 128 to 255, or single bytes */
int  tfq_utf8(void);
void tfq_hostname(char *buf, int size);
int  tfq_lines(void);
/* the status row's width in columns (0: as tfq_columns) */
int  tfq_status_columns(void);

#ifdef __cplusplus
}
#endif

#endif /* TFQT_H */
