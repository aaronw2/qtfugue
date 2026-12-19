#!/usr/bin/env python3
"""Drive tf in a pty with a UTF-8 locale; check the screen and what the server gets.

Usage: utf8test.py TFBINARY TFLIBDIR [visual|line] [LANG]

Needs the Python packages pyte and wcwidth, and a UTF-8 locale (en_US.UTF-8
unless LANG is given).  It connects only to a server of its own on this
computer, and keeps its files, and tf's HOME, in a temporary directory.
Exits with status 1 if a check fails."""
import atexit, os, pty, select, shutil, socket, struct, sys, tempfile, termios, fcntl, threading, time
import pyte

if len(sys.argv) < 3:
    sys.exit(__doc__)
tf, lib = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
mode = sys.argv[3] if len(sys.argv) > 3 else 'visual'
lang = sys.argv[4] if len(sys.argv) > 4 else 'en_US.UTF-8'
here = tempfile.mkdtemp(prefix='tf-utf8test-')
atexit.register(shutil.rmtree, here, ignore_errors=True)
COLS, ROWS = 80, 60
WRAP = COLS - 1     # tf's default wrapsize

# ---- fake server -------------------------------------------------------
received = bytearray()
ls = socket.socket(); ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
ls.bind(('127.0.0.1', 0)); ls.listen(1)
port = ls.getsockname()[1]

LINES = [
    "café".encode(),
    "ÉTÉ".encode(),
    b"x" * 78 + "日本語の行".encode(),              # wide char across the wrap column
    b"bad \xfe\xc3 end",                           # not UTF-8
    b"c1 \xc2\x9b31mred\x1b[m end",                 # U+009B is CSI
    b"nel \xc2\x85 end",                            # C1 control: not sent to the terminal
    "accent e\u0301 done".encode(),                 # combining mark
    "À€ shown".encode(),                            # both contain the byte 0x80
    "tab\there".encode(),
    "wide\t日\there".encode(),
    b"\x1b[3mital\x1b[0m \x1b[9mstrike\x1b[0m \x1b[38;2;255;128;0mrgb\x1b[0m",
]

def server():
    c, _ = ls.accept()
    for l in LINES:
        c.sendall(l + b"\r\n")
    c.settimeout(0.2)
    end = time.time() + 90
    while time.time() < end:
        try:
            d = c.recv(4096)
            if not d: break
            received.extend(d)
        except socket.timeout:
            pass
threading.Thread(target=server, daemon=True).start()

# ---- tf script ---------------------------------------------------------
script = os.path.join(here, 'u8.tf')
with open(script, 'w', encoding='utf-8') as f:
    f.write(f"""/set visual={'on' if mode == 'visual' else 'off'}
/set clock=off
/def -F -mregexp -t"^caf.$$" re1 = /echo [regexp dot matched one character]
/def -F -mglob -t"caf?" gl1 = /echo [glob ? matched one character]
/def -F -mregexp -t"^été$$" re2 = /echo [caseless match outside ASCII]
/def -F -mregexp -t"^\\\\w+$$" re3 = /echo [\\\\w matched %P0]
/def -b'^B' = /dokey_left
/def -b'^F' = /dokey_right
/def -b'^A' = /dokey_home
/def -b'^E' = /dokey_end
/def -b'^T' = /kb_transpose_chars
/def -b'^O' = /set insert=0
/def -b'^P' = /set insert=1
/eval /echo [utf8=$[utf8] char=$[char(9786)] ascii=$[ascii("☃")] upper=$[toupper("café")] strlen=$[strlen("é")]]
/addworld -Tlp wörld日本 127.0.0.1 {port}
/connect wörld日本
""")

# ---- tf in a pty -------------------------------------------------------
pid, fd = pty.fork()
if pid == 0:
    env = {k: v for k, v in os.environ.items() if not k.startswith('LC_')}
    env.pop('COLORTERM', None)
    env.update(LANG=lang, TERM='xterm', HOME=here, TZ='UTC')
    os.execve(tf, [tf, '-n', '-f' + script, '-L' + lib], env)
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', ROWS, COLS, 0, 0))
screen = pyte.Screen(COLS, ROWS)
stream = pyte.ByteStream(screen)
raw = bytearray()

def pump(t=0.6):
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.05)
        if r:
            try: d = os.read(fd, 65536)
            except OSError: return
            raw.extend(d); stream.feed(d)

def type_(b, t=0.4):
    os.write(fd, b); pump(t)

def rows():
    return [l.rstrip() for l in screen.display]

fails = 0
def check(name, ok, detail=''):
    global fails
    print(('ok   ' if ok else 'FAIL ') + name + ('' if ok else '   ' + detail))
    fails += 0 if ok else 1

def find(text):
    return [i for i, l in enumerate(rows()) if text in l]

pump(3)
out = rows()

# ---- output ----
# printed while the screen was being set up, so read it from the stream
check('functions', '[utf8=on char=☺ ascii=9731 upper=CAFÉ strlen=2]'.encode() in raw,
      repr(raw[raw.find(b'[utf8='):][:60]))
check('café shown', any(l == 'café' for l in out))
check('regexp . is one character', find('[regexp dot matched one character]') != [])
check('glob ? is one character', find('[glob ? matched one character]') != [])
check('caseless regexp outside ASCII', find('[caseless match outside ASCII]') != [])
check('\\w matches letters outside ASCII', find('[\\w matched café]') != [], '')
xs = find('x' * 78)
check('wide char not split at the edge',
      xs != [] and rows()[xs[0]] == 'x' * 78 and rows()[xs[0] + 1].lstrip().startswith('日本語の行'),
      repr(rows()[xs[0]:xs[0] + 2]) if xs else 'no x line')
check('bad bytes shown as U+FFFD', any(l == 'bad \ufffd\ufffd end' for l in out),
      repr([l for l in out if l.startswith('bad')]))
check('italic, strikethrough and 24-bit color shown',
      all(s in raw for s in (b'\x1b[3mital', b'\x1b[9mstrike', b'\x1b[38;5;208mrgb')))
c1 = find('c1 red end')
check('U+009B works as CSI', c1 != [] and screen.buffer[c1[0]][3].fg == 'red',
      repr([l for l in out if l.startswith('c1')]))
check('C1 control shown, not obeyed', any(l == 'nel \ufffd end' for l in out),
      repr([l for l in out if l.startswith('nel')]))
check('combining mark', any('accent e\u0301 done' in l or 'accent é done' in l for l in out),
      repr([l for l in out if 'accent' in l]))
check('characters containing 0x80', any(l == 'À€ shown' for l in out),
      repr([l for l in out if 'shown' in l]))
check('tab', any(l == 'tab     here' for l in out), repr([l for l in out if l.startswith('tab')]))
check('tab after wide char', any(l == 'wide    日      here' for l in out),
      repr([l for l in out if l.startswith('wide')]))
if mode == 'visual':
    st = [l for l in out if 'wörld日本' in l and '_' in l]
    check('status line shows the world name', st != [], repr(out[-6:]))
    if st:
        import wcwidth
        check('status line keeps its width', wcwidth.wcswidth(st[0]) == COLS,
              str(wcwidth.wcswidth(st[0])))

# ---- input ----
def input_row():
    r = rows()
    return r[screen.cursor.y]

type_('say héllo 日本 À€\r'.encode())
type_('abc日本'.encode())
type_(b'\x02\x02')              # left, left: before 日
type_(b'\x7f')                  # backspace: deletes c
type_('é'.encode())
check('edit in the middle', input_row().startswith('abé日本'), repr(input_row()))
check('cursor after é', screen.cursor.x == len('abé'), str(screen.cursor.x))
type_(b'\x05\r')                # end, enter
type_(b'\xc3', 0.4)            # a character split across two reads
type_(b'\xa9\x06\r')            # rest of é, then right (no-op), enter
type_(b'tr' + 'é'.encode() + b'x\x02\x14\r')   # transpose é and x
type_(('日' * 45).encode(), 0.8)  # wider than one row
per = WRAP // 2
wrow = [i for i, l in enumerate(rows()) if l == '日' * per] if mode == 'visual' else find('日' * 10)
check('long input wraps by whole characters', wrow != [] and
      (mode != 'visual' or rows()[wrow[0] + 1] == '日' * (45 - per)),
      repr(rows()[-4:]))
type_(b'\x01', 0.5)              # home
if mode == 'visual':
    check('home goes to the first row', screen.cursor.x == 0 and wrow and screen.cursor.y == wrow[0],
          '%d,%d' % (screen.cursor.x, screen.cursor.y))
type_(b'\x05\r', 0.8)
pump(1.5)
got = bytes(received)
check('sent intact (incl. bytes 0x80)', 'say héllo 日本 À€\r\n'.encode() in got, repr(got[:80]))
check('sent edited line', 'abé日本\r\n'.encode() in got, repr(got))
check('sent split character', 'é\r\n'.encode() in got.replace('abé'.encode(), b''), repr(got))
check('transpose by character', 'trxé\r\n'.encode() in got, repr(got))
check('sent long line', ('日' * 45 + '\r\n').encode() in got)
received.clear()
type_('\x1b3é\r'.encode())                 # count 3: repeat a 2-byte character
type_('x日本語\x1b2\x7f\r'.encode())        # count 2: backspace two characters
type_('abc\x01\x0fé日\x10\r'.encode())     # overwrite two characters with two
pump(1.5)
got = bytes(received)
check('count repeats a whole character', 'ééé\r\n'.encode() in got, repr(got))
check('count deletes whole characters', 'x日\r\n'.encode() in got, repr(got))
check('overwrite by character', 'é日c\r\n'.encode() in got, repr(got))
type_(b'/set utf8=off\r', 0.8)
type_(b'/set utf8=on\r', 0.8)
if mode == 'visual':
    import signal, wcwidth
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', ROWS, 100, 0, 0))
    screen.resize(ROWS, 100)
    os.kill(pid, signal.SIGWINCH); pump(1.5)
    st = [l for l in rows() if 'wörld日本' in l and '_' in l]
    check('status line after toggling %utf8 and a resize',
          st != [] and wcwidth.wcswidth(st[0]) == 100, repr(st))
# ---- the mouse wheel ----
ON, OFF = b'\x1b[?1000h\x1b[?1006h', b'\x1b[?1006l\x1b[?1000l'
UP, DOWN = b'\x1b[<64;5;5M', b'\x1b[<65;5;5M'
check('mouse left alone by default', ON not in raw)
type_(b'/for i 1 200 /echo -- mark %i.\r', 1.5)
def top():
    return next((int(l.split()[1][:-1]) for l in rows() if l.startswith('mark ')), None)
start = len(raw)
type_(b'/set mouse=on\r', 0.8)
if mode != 'visual':
    check('mouse left to the terminal without visual mode', ON not in raw[start:])
else:
    check('%mouse asks for reports', ON in raw[start:])
    type_(b'typed', 0.4)
    was = top()
    type_(UP)
    check('wheel up scrolls back 3 lines', was and top() == was - 3, repr((was, top())))
    type_(b'\x1b[<0;5;5M\x1b[<0;5;5m\x1b[<68;5;5M' + UP)	# a click; Shift and the wheel
    check('clicks do nothing', top() == was - 9, repr((was, top())))
    for part in (b'\x1b', b'[', b'<6', b'4;5', b';5', b'M'):
        type_(part, 0.15)
    check('a report in pieces', top() == was - 12, repr((was, top())))
    type_(DOWN * 2)
    check('wheel down scrolls forward', top() == was - 6, repr((was, top())))
    check('the input line is left alone', any(l == 'typed' for l in rows()), repr(rows()[-4:]))
    type_(DOWN * 10)
    check('wheel down stops at the end', top() == was, repr((was, top())))
    type_(UP * 200, 2.5)
    check('wheel up stops at the top', sum(l != '' for l in rows()) > ROWS - 6, repr(rows()[:6]))
    type_(DOWN * 200, 2.5)
    check('and back', top() == was, repr((was, top())))
    type_(b'\x1b[<6x', 0.5)
    check('not a report: typed', any('6x' in l for l in rows()[-4:]), repr(rows()[-4:]))
    type_(b'\x15', 0.3)
    start = len(raw); type_(b'/set visual=off\r', 0.8)
    check('visual mode off: no reports', OFF in raw[start:] and ON not in raw[start:])
    type_(b'/set visual=on\r', 0.8)
    start = len(raw); type_(b'/set mouse=off\r', 0.8)
    check('%mouse off: no reports', OFF in raw[start:])
    type_(b'/set mouse=on\r', 0.8)
    start = len(raw)
os.write(fd, b'/quit\r'); pump(1)
if mode == 'visual':
    check('reports are off after /quit', OFF in raw[start:])
print('%d failed' % fails)
sys.exit(1 if fails else 0)
