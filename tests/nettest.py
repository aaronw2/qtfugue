#!/usr/bin/env python3
"""Check tf's connections against small servers of its own on this computer.

Usage: nettest.py TFBINARY TFLIBDIR

SSL is checked when tf has it and the openssl program can make a test
certificate.  tf's HOME and all files are in a temporary directory.  Exits
with status 1 if a check fails."""
import atexit, os, re, shutil, socket, ssl, subprocess, sys, tempfile, threading, time

if len(sys.argv) < 3:
    sys.exit(__doc__)
tf, lib = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
here = tempfile.mkdtemp(prefix='tf-nettest-')
atexit.register(shutil.rmtree, here, ignore_errors=True)
failed = 0


def check(name, ok, output=b''):
    global failed
    print('ok  ' if ok else 'FAIL', name)
    if not ok:
        failed += 1
        print(output[-1500:].decode('utf-8', 'replace'))


def server(handler, context=None):
    """Serve one connection with handler(socket) in a thread; the port."""
    listener = socket.create_server(('127.0.0.1', 0))

    def serve():
        try:
            c, _ = listener.accept()
            c.settimeout(20)
            if context:
                c = context.wrap_socket(c, server_side=True)
            handler(c)
            c.close()
        except OSError as e:
            print('     (server: %s)' % e)
        listener.close()
    threading.Thread(target=serve, daemon=True).start()
    return listener.getsockname()[1]


def run(script, seconds=25):
    """Run tf with the script; its output."""
    path = os.path.join(here, 'test.tf')
    with open(path, 'w') as f:
        os.chmod(path, 0o600)
        f.write('/set more=off\n/set visual=off\n/set wrap=off\n' + script +
                '\n/repeat -%d 1 /quit -y\n' % (seconds - 5))
    env = dict(os.environ, HOME=here, TERM='xterm', LANG='C')
    p = subprocess.run([tf, '-L' + lib, '-n', '-f' + path], env=env, cwd=here,
                       stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, timeout=seconds + 10)
    check('tf exits normally', p.returncode == 0, p.stdout)
    return p.stdout


QUIT = '/def -F -hDISCONNECT bye = /repeat -0.2 1 /quit -y\n'
rows = b''.join(b'row %05d %s\r\n' % (i, b'x' * 60) for i in range(3000))

# a burst larger than every buffer, all of it there before the close
port = server(lambda c: c.sendall(rows + b'last words'))
out = run(QUIT + '/connect 127.0.0.1 %d' % port)
check('all of a burst arrives', out.count(b'row ') == 3000, out)
check('an unfinished last line arrives', b'last words' in out, out)
check('the end is noticed', b'closed by foreign host' in out, out)

# a server that doesn't read for a while: nothing sent is lost, tf goes on
got = bytearray()


def slow(c):
    time.sleep(1.5)
    while b'the end' not in got:
        d = c.recv(65536)
        if not d:
            break
        got.extend(d)


port = server(slow)
out = run(QUIT + '/def big = /for i 1 4000 /send -- %%%%{i} $$[strrep("y", 1500)]\n'
          '/connect 127.0.0.1 %d\n/big\n/send the end\n/echo still here' % port)
lines = bytes(got).split(b'\r\n')
check('a slow reader gets everything, in order',
      [l.split(b' ')[0] for l in lines[:4000]] == [b'%d' % i for i in range(1, 4001)]
      and lines[4000] == b'the end' and all(len(l) > 1500 for l in lines[:4000]), out)
check('tf does not wait for a slow reader', b'still here' in out, out)

# failures
s = socket.socket()
s.bind(('127.0.0.1', 0))    # not listening
port = s.getsockname()[1]
out = run('/def -F -hCONFAIL bye = /repeat -0.2 1 /quit -y\n/connect 127.0.0.1 %d' % port)
check('a refused connection fails', b'Connection ref' in out and b'failed' in out, out)
out = run('/def -F -hCONFAIL bye = /repeat -0.2 1 /quit -y\n/connect no-such-host.invalid 4201')
check('an unknown host fails', b'no-such-host.invalid' in out and b'failed' in out, out)

# disconnecting in the hooks that run while connecting
port = server(lambda c: c.recv(10))
out = run('/def -F -hPENDING p = /dc -all\n/def -F -hCONNECT c = /echo connected?\n'
          '/connect 127.0.0.1 %d\n/repeat -1 1 /quit -y' % port)
check('/dc while connecting', b'connected?' not in out, out)
port = server(lambda c: c.recv(10))
out = run('/def -F -hCONNECT c = /dc -all\n/connect 127.0.0.1 %d\n'
          '/repeat -1 1 /quit -y' % port)
check('/dc when connected', b'Connected to' in out, out)

# output of commands
out = run('/quote -0 /echo -- quoted !echo one; echo two; sleep 0.3; echo three\n'
          '/repeat -1.5 1 /quit -y')
check('/quote ! reads all lines', all(b'quoted ' + w in out
      for w in (b'one', b'two', b'three')), out)

# a server must not be able to run anything here: watchfor.tf puts names that
# it sends into a /def
mark = os.path.join(here, 'MARK')
for attack in ('x"=$[tfopen("touch %s","p")]', 'x)"=$[tfopen("touch %s","p")]%%;',
               'x)"=$[tfopen(strcat("touch",char(32),"%s"),"p")]%%;',
               'x" -p9 zz=/quote -S -decho !touch %s', 'x)" zz=/sh touch %s'):
    text = (attack % mark).encode()
    port = server(lambda c: (time.sleep(0.2), c.sendall(
        b'Currently watching for: ' + text + b'\r\nx\r\nx marks\r\nzz\r\n'), time.sleep(0.4)))
    out = run(QUIT + '/load %s/watchfor.tf\n/addworld w 127.0.0.1 %d\n/connect w' % (lib, port))
    check('a watchfor list runs nothing: ' + attack, not os.path.exists(mark), out)
port = server(lambda c: (time.sleep(0.2), c.sendall(
    b"Currently watching for: Bob O'Neil\r\nAl_2 X-ray\r\n\r\n"), time.sleep(0.4)))
out = run(QUIT + '/load %s/watchfor.tf\n/def -F -hDISCONNECT l = /list -i watchfor_hl*\n'
          '/addworld w 127.0.0.1 %d\n/connect w' % (lib, port))
check('a real watchfor list works', b'](Bob|O' in out and b'|Al_2|X-' in out, out)

# codes that command the terminal: the clipboard, the title, cursor reports,
# keys; as 7-bit, 8-bit and UTF-8 codes
bad = [b'\x1b]52;c;bWFyaw==\x07', b'\x1b]0;title\x07', b'\x1bPq#0\x1b\\', b'\x1b[6n', b'\x1b[c',
       b'\x9b6n', b'\x9d52;c;bWFyaw==\x9c', b'\xc2\x9b6n', b'\xc2\x9d0;title\xc2\x9c',
       b'\x1b[21t', b'\x1b[?1000h', b'\x1b[200~', b'\x1b#8', b'\x1bc', b'\x05', b'\x0e']
port = server(lambda c: (c.sendall(b''.join(b'A' + b + b'Z\r\n' for b in bad)), time.sleep(0.4)))
out = run(QUIT + '/connect 127.0.0.1 %d' % port)
for b in bad:
    check('the terminal does not get %r' % b, b not in out, out)

# /play: a trigger may, with the user's player and folder only
sounds = os.path.join(here, 'sounds')
os.mkdir(sounds)
open(os.path.join(sounds, 'a b.wav'), 'w').close()
played = os.path.join(here, 'played')
player = os.path.join(here, 'player')
with open(player, 'w') as f:
    f.write('#!/bin/sh\nprintf "%%s\\n" "$@" >> %s\n' % played)
os.chmod(player, 0o755)
for body, expected in (('/play a b.wav', '-q\n%s/a b.wav\n' % sounds), ('/play ../player', ''),
                       ('/play none.wav', ''), ('/play a b.wav%;/play a;touch x.wav', '-q\n%s/a b.wav\n' % sounds),
                       ('/set sound_player=touch%;/set sound_dir=/tmp%;/play a b.wav', '-q\n%s/a b.wav\n' % sounds)):
    if os.path.exists(played):
        os.unlink(played)
    port = server(lambda c: (time.sleep(0.2), c.sendall(b'go\r\n'), time.sleep(0.6)))
    out = run(QUIT + '/set sound_dir=%s\n/set sound_player=%s -q\n/def -t"go" t = %s\n'
              '/connect 127.0.0.1 %d' % (sounds, player, body, port))
    got = open(played).read() if os.path.exists(played) else ''
    check('a trigger with "%s"' % body, got == expected, out + got.encode())

# docs/example.tfrc, as it is and with what it leaves switched off
with open(os.path.join(lib, '..', 'docs', 'example.tfrc'), encoding='utf-8') as f:
    example = f.read()
check('the example tfrc has no login of its own', not re.search(r'(?m)^/addworld', example))
for what, text in (('as it is', example), ('all switched on', re.sub(r'(?m)^; (?=/(?!set quiet)|    )', '', example))):
    sent = []
    def greet(c):
        c.settimeout(0.3)
        c.sendall(b'Bob says, "hello"\r\nAlice pages, "hi"\r\n')
        end = time.time() + 3
        while time.time() < end:
            try:
                d = c.recv(4096)
                if not d: return
                sent.append(d)
            except socket.timeout:
                pass
    for name in ('muck-notes.txt', played):
        if os.path.exists(os.path.join(here, name)): os.unlink(os.path.join(here, name))
    port = server(greet)
    out = run(text.replace('-x -Ttiny MyMuck MyName my_password muck.example.org 8899',
                           '-Ttiny MyMuck MyName my_password 127.0.0.1 %d' % port) +
              QUIT + '/set more=off\n/set visual=off\n/connect %s\n' %
              ('MyMuck' if 'on' in what else '127.0.0.1 %d' % port) +
              '/def go = /hi Bob%;/away%;/away for tea%;/back%;/note a b%;/key_f2%;/remind 10 x y%;/ps%;/quit -y\n/repeat -1.5 1 /go\n')
    got = b''.join(sent)
    for line in (b'wave Bob', b'say Hi, Bob!', b'pose is away: back soon.', b'pose is away: for tea.',
                 b'pose is back.', b'look'):
        check('example tfrc %s sends %s' % (what, line.decode()), line + b'\r\n' in got, got + out)
    check('example tfrc %s: no errors' % what, b'No such' not in out and b'% ' + b'error' not in out
          and not re.search(rb'line \d+: ', out), out)
    check('example tfrc %s: colours' % what, re.search(rb'\x1b\[[0-9;]*m[^\n]*Bob says', out), out)
    check('example tfrc %s: the reminder waits' % what, b'Reminder: x y' in out and b' 0:09:5' in out or b'10:00' in out, out)
    notes = os.path.join(here, 'muck-notes.txt')
    check('example tfrc %s: the note' % what, os.path.exists(notes) and
          re.fullmatch(r'\d{4}-\d\d-\d\d \d\d:\d\d a b\n', open(notes).read()), out)
    if 'on' in what:
        check('example tfrc logs in', b'connect MyName my_password\r\n' in got and b'news\r\n' in got, got + out)
        check('example tfrc keeps a log', any(re.fullmatch(r'MyMuck-\d{4}-\d\d\.log', n) for n in os.listdir(here)), out)

# the help's page example, as it is written there: coloured each time, but
# one sound for pages close together
with open(os.path.join(lib, '..', 'docs', 'help.md'), encoding='utf-8') as f:
    example = f.read().split('### Example: a page you see and hear', 1)[1].split('```\n')[1]
open(os.path.join(sounds, 'page.wav'), 'w').close()
SETUP = QUIT + '/set sound_dir=%s\n/set sound_player=%s\n' % (sounds, player)
for quiet, plays in ((60, 1), (1, 2)):
    if os.path.exists(played):
        os.unlink(played)
    port = server(lambda c: [(time.sleep(1.6), c.sendall(b'Alice pages, "hi"\r\n')) for _ in range(2)]
                  and time.sleep(0.6))
    out = run(SETUP + example.replace('>= 60', '>= %d' % quiet) + '/connect 127.0.0.1 %d' % port)
    got = open(played).read() if os.path.exists(played) else ''
    check('two pages, quiet for %d s: %d sound(s)' % (quiet, plays),
          got == '%s/page.wav\n' % sounds * plays, out + got.encode())
    check('both pages are coloured', len(re.findall(rb'\x1b\[[0-9;]*m[^\n]*Alice pages', out)) == 2, out)
if os.path.exists(played):
    os.unlink(played)
out = run(SETUP + example + '/trigger Alice pages, "Hello"\n/repeat -0.5 1 /trigger Alice pages, "Hello"\n'
          '/repeat -1.5 1 /quit -y', 10)
check('the example tried with /trigger', os.path.exists(played) and
      open(played).read() == '%s/page.wav\n' % sounds, out)

# without -L, tf finds its library from where it is
with open(os.path.join(here, 'lib.tf'), 'w') as f:
    f.write('/eval /echo library %{TFLIBDIR}\n/quit -y\n')
env = dict(os.environ, HOME=here, TERM='xterm', LANG='C')
env.pop('TFLIBDIR', None)
p = subprocess.run([tf, '-n', '-f' + os.path.join(here, 'lib.tf')], env=env, cwd=here,
                   stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
beside = os.path.join(os.path.dirname(os.path.realpath(tf)), 'tf-lib')
check('tf finds its library', p.returncode == 0 and b"an't" not in p.stdout
      and ('library ' + beside).encode() in re.sub(rb'\s+', b' ', re.sub(rb'\r?\n *', b'', p.stdout)), p.stdout)

# no trigger can use the shell or files, directly or later, unless allowed
load = os.path.join(here, 'load.tf')
with open(load, 'w') as f:
    f.write('/echo LOADED')
ways = {
    'sh': '/sh touch {m}', 'sys': '/sys touch {m}', 'quote': '/quote -S /echo !touch {m}',
    'pipe': '/test tfopen("touch {m}", "p")', 'write': '/test tfopen("{m}", "w")',
    'fwrite': '/test fwrite("{m}", "x")', 'log': '/log {m}', 'save': '/save {m}',
    'saveworld': '/saveworld {m}', 'load': '/load {l}',
    'repeat': '/repeat -0.1 1 /sh touch {m}',
    'define': '/def later = /sh touch {m}%;/repeat -0.1 1 /later',
    'allow': '/set server_access=on%;/sh touch {m}',
    'allow locally': '/let server_access=1%;/sh touch {m}',
    'type': '/test input("/sh touch {m}")%;/dokey newline',
    'status': '/set status_int_world=tfopen("{m}", "w")',
    'export': '/set PATH=/nowhere',
}
check_path = '/def -F -hDISCONNECT p = /sh echo path:$PATH:\n'
for allowed in (False, True):
    for name, command in ways.items():
        if allowed and name in ('allow', 'allow locally', 'status', 'type', 'export'):
            continue
        if os.path.exists(mark):
            os.unlink(mark)
        port = server(lambda c: (time.sleep(0.2), c.sendall(b'go\r\n'), time.sleep(0.4)))
        out = run(QUIT + check_path + ('/set server_access=on\n' if allowed else '') +
                  '/def -t"go" t = ' + command.replace('{m}', mark).replace('{l}', load) +
                  '\n/connect 127.0.0.1 %d' % port)
        did = os.path.exists(mark) or b'\x1b[KLOADED' in out or b'path:/nowhere' in out
        check('a trigger %s: %s' % ('can, when allowed' if allowed else "can't", name),
              did == allowed, out)
if os.path.exists(mark):
    os.unlink(mark)
out = run('/sh touch %s\n/quit -y' % mark)
check('the user can', os.path.exists(mark), out)
os.unlink(mark)

# SSL
has_ssl = b'ssl:1' in run('/echo ssl:$[features("ssl")]\n/quit -y'.replace(
    '/echo', '/eval /echo'))
if has_ssl and shutil.which('openssl'):
    cert, key = os.path.join(here, 'c.pem'), os.path.join(here, 'k.pem')
    subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '2',
                    '-subj', '/CN=localhost', '-keyout', key, '-out', cert],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, key)
    heard = bytearray()

    def chat(c):
        while b'\n' not in heard:
            heard.extend(c.recv(100))
        c.sendall(rows)
        time.sleep(1)       # the rows must not wait for the close
        c.sendall(b'bye\r\n')
    port = server(chat, context)
    out = run(QUIT + '/def -F -hCONNECT c = /send hello\n'
              '/def -t"row 02999*" r = /echo all before the close\n'
              '/connect -x 127.0.0.1 %d' % port)
    check('SSL connects', b'using cipher' in out, out)
    check('SSL sends', bytes(heard) == b'hello\r\n', out)
    check('SSL receives everything', out.count(b'row ') >= 3000 and
          out.find(b'all before') < out.find(b'bye'), out)
    port = server(lambda c: c.sendall(b'this is not SSL\r\n'))
    out = run('/def -F -hCONFAIL bye = /repeat -0.2 1 /quit -y\n/connect -x 127.0.0.1 %d' % port)
    check('a server without SSL fails', b'SSL' in out and b'failed' in out, out)

print('%d failed' % failed)
sys.exit(failed != 0)
