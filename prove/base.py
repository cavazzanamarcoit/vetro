# SPDX-License-Identifier: GPL-3.0-only
"""Attrezzi comuni alle prove dei plugin (vedi prove/isola.sh)."""
import gi, os, subprocess as S, sys, time
gi.require_version('Gtk', '3.0'); gi.require_version('Gdk', '3.0')
from gi.repository import Gtk, Gdk, GLib, Gio
Q, F, O = os.environ['Q'], os.environ['F'], os.environ['O']; P = Q + '/build/vetro-pannello'; INI = O + '/c/vetro/pannello.ini'; male = 0
def dormi(s):
    f = time.time() + s
    while time.time() < f:
        while Gtk.events_pending(): Gtk.main_iteration_do(False)
        time.sleep(.004)
def attendi(f, s=4):
    t = time.time() + s
    while time.time() < t:
        if f(): return True
        dormi(.05)
    return bool(f())
def esito(n, a, b):
    global male; ok = a == b; male += not ok; print(('OK      ' if ok else 'ERRORE  ') + n + ('' if ok else f': atteso {a!r}, trovato {b!r}'), flush=True)
def x(*a, d=.12): r = S.run(['xdotool', *map(str, a)], capture_output=True, text=True).stdout.split(); dormi(d); return r
def foto(n): S.run(['xfce4-screenshooter', '-f', '-s', f'{F}/{n}.png'], stderr=S.DEVNULL)
def az(n, d=.35): S.run([P, '--' + n], stderr=S.DEVNULL); dormi(d)
def fogli(): return x('search', '--onlyvisible', '--name', '^Vetro$', d=0)
def finestre(nome): return x('search', '--onlyvisible', '--name', nome, d=0)
def geo(w):
    r = dict(l.split('=') for l in S.run(['xdotool', 'getwindowgeometry', '--shell', w], capture_output=True, text=True).stdout.split() if '=' in l); return tuple(int(r.get(k, 0)) for k in ('X', 'Y', 'WIDTH', 'HEIGHT'))      # zeri se e appena sparita
def clic(px, py, b=1, d=.2): x('mousemove', int(px), int(py), d=.05); x('click', b, d=d)
def pannello():
    p = S.Popen([P]); assert attendi(lambda: finestre('^vetro-pannello$'), 6), 'il pannello non parte'; dormi(.6); return p
def ini(a, b): t = open(INI).read(); assert a in t; open(INI, 'w').write(t.replace(a, b)); dormi(.8)
def fine(*p):
    for q in p: q.terminate(); q.wait(5)
    print('Tutto riuscito' if not male else f'{male} prove fallite'); sys.exit(male > 0)
