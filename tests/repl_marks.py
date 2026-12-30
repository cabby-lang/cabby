#!/usr/bin/env python3
"""The session in Cabemu (TERM_PROGRAM=cabemu): its prompts and each input
marked as bash marks its commands there (OSC 133): A before a prompt, A;k=s
before a further line's, C as an input runs, D;0 when it's done (D;1 when it
didn't check, or panicked); and none of them in another terminal.

    repl_marks.py path/to/cabby

Prints what's wrong, and exits 1, if anything is."""
import os, pty, select, sys, time

CLI = sys.argv[1] if len(sys.argv) > 1 else './cabby'

def session(env, lines):
    pid, fd = pty.fork()
    if pid == 0:
        os.environ.update(env)
        os.environ['TERM'] = 'xterm-256color'
        os.execv(CLI, [CLI])
    out = b''
    def pump(t):
        nonlocal out
        end = time.time() + t
        while time.time() < end:
            if select.select([fd], [], [], 0.02)[0]:
                try:
                    d = os.read(fd, 65536)
                except OSError:
                    return
                out += d
                for _ in range(d.count(b'\x1b[6n')):
                    os.write(fd, b'\x1b[2;1R')
    pump(1.5)
    for line in lines:
        os.write(fd, line.encode() + b'\r')
        pump(1.0)
    os.write(fd, b'exit\r')
    pump(1.0)
    os.write(fd, b'n\r')   # (not kept: the session's offer to save it)
    pump(0.5)
    try:
        os.kill(pid, 9)
        os.waitpid(pid, 0)
    except (ProcessLookupError, ChildProcessError):
        pass
    return out.decode('utf-8', 'replace')

bad = []
A, S, C, D0, D1 = '\x1b]133;A\x07', '\x1b]133;A;k=s\x07', '\x1b]133;C\x07', '\x1b]133;D;0\x07', '\x1b]133;D;1\x07'
got = session({'TERM_PROGRAM': 'cabemu'}, ['int x = 3', 'println x + 1', 'println nothing_here', 'int twice int n {', '\treturn n * 2', '}', 'println twice(5)'])
if got.count(A) < 6:
    bad.append('a prompt marked (A) before each input: %d of them' % got.count(A))
if S not in got:
    bad.append("a further line's prompt marked (A;k=s)")
if got.count(C) < 5:
    bad.append('each input marked as it runs (C): %d of them' % got.count(C))
if D1 not in got:
    bad.append("an input that didn't check: D;1")
if got.count(D0) < 4:
    bad.append('each one done: D;0, %d of them' % got.count(D0))
if '4' not in got or '10' not in got:
    bad.append('the inputs ran: ' + repr(got[-400:]))
got = session({'TERM_PROGRAM': 'xterm', 'LC_TERMINAL': ''}, ['println 1 + 1'])
if '\x1b]133;' in got:
    bad.append('no marks in another terminal')
got = session({'TERM_PROGRAM': 'other', 'LC_TERMINAL': 'cabemu'}, ['println 2'])
if C not in got:
    bad.append('marked over ssh too (LC_TERMINAL=cabemu)')
for b in bad:
    print(b)
sys.exit(1 if bad else 0)
