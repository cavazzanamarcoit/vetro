#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=orologio
"""
from base import *
T = Q + '/build/vetro-finestre'; C = O + '/c/vetro/'; FI = C + 'finestre.ini'
base = '[finestre]\ngap=8\nmargine=8\nraggio=12\naggancio=si\nvicine=si\nangolo_alto_destra=scrivania\n'
open(FI, 'w').write(base); open(C + 'regole.ini', 'w').write('[regole]\n# nota\nRegolata=2|destra\nMezza = 0 | sinistra\n')
PR = O + '/f.py'; open(PR, 'w').write('''import sys, gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk, GLib, Gdk
n = sys.argv[1]; GLib.set_prgname(n); Gdk.set_program_class(n); w = Gtk.Window(title=n); w.add(Gtk.Label(label=n)); w.set_size_request(int(sys.argv[2]) if len(sys.argv) > 2 else -1, -1); w.set_default_size(400, 260); w.show_all(); w.connect('destroy', Gtk.main_quit); Gtk.main()''')
pr = []
def apri(n, *a): pr.append(S.Popen(['python3', PR, n, *map(str, a)])); attendi(lambda: id(n), 6); dormi(.5); return id(n)
def id(n): r = [w for w in S.run(['xdotool', 'search', '--class', f'^{n}$'], capture_output=True, text=True).stdout.split() if S.run(['xwininfo', '-id', w], capture_output=True, text=True).stdout.count('Corners')and vera(w)[2] > 20]; return r[0] if r else None
def vera(w):
    t = S.run(['xwininfo', '-id', w], capture_output=True, text=True).stdout; f = lambda k: int(t.split(k + ':')[1].split()[0]); return (f('Absolute upper-left X'), f('Absolute upper-left Y'), f('Width'), f('Height')) if 'Width' in t else (0,) * 4
def trascina(w, fx, fy, tasto=1, prima=None, passi=8):
    x('windowactivate', '--sync', w); g = vera(w); px, py = (g[0] + g[2] // 2, g[1] + g[3] // 2) if prima is None else prima; x('mousemove', px, py); x('keydown', 'alt'); x('mousedown', tasto)
    for i in range(1, passi + 1): x('mousemove', int(px + (fx - px) * i / passi), int(py + (fy - py) * i / passi), d=.03)
    x('mousemove', fx, fy, d=.12)
def molla(tasto=1): x('mouseup', tasto); x('keyup', 'alt', d=.35)
def vel(): return finestre('^vetro-aggancio$')
for k in ('tile_on_move', 'wrap_windows', 'snap_to_border', 'snap_to_windows'): S.run(['xfconf-query', '-c', 'xfwm4', '-p', '/general/' + k, '-n', '-t', 'bool', '-s', 'false'])
S.run(['xfconf-query', '-c', 'xfwm4', '-p', '/general/theme', '-n', '-t', 'string', '-s', 'Vetro']); os.symlink(O + '/d/themes', O + '/casa/.themes')
wm = S.Popen(['xfwm4'], env={**os.environ, 'HOME': O + '/casa'}); dormi(1); p = pannello(); s = S.Popen([T, 'angoli']); dormi(.4)
a = apri('Uno'); b = apri('Due'); c = apri('Tre'); g0 = vera(a)
LA, AL = 1280, 800; H = AL - 46 - 16          # sotto c'e il pannello: 38 + 8 di margine
trascina(a, 2, 400); esito('anteprima al bordo sinistro', True, bool(vel()) and vera(vel()[0]) == (8, 8, 628, H)); molla(); esito('agganciata a meta sinistra', ((8, 8, 628, H), []), (vera(a), vel()))
trascina(b, LA - 2, 100); molla(); esito('angolo in alto a destra', (644, 8, 628, (H - 8) // 2), vera(b))
trascina(c, LA - 2, 760); molla(); esito('angolo in basso a destra', (644, 16 + (H - 8) // 2, 628, H - 8 - (H - 8) // 2), vera(c)); foto('tre')
g = vera(a); trascina(a, g[0] + g[2] - 200, 400, 3, (g[0] + g[2] - 6, 400)); dur = vera(b)[0]; molla(3); A, B, D = vera(a), vera(b), vera(c)
esito('le due vicine hanno seguito il confine', (True, A[0] + A[2] + 8, A[0] + A[2] + 8, 1272, 1272), (A[2] < 500, B[0], D[0], B[0] + B[2], D[0] + D[2])); esito('gia durante il movimento', True, abs(dur - B[0]) < 40)
g = vera(b); trascina(b, 900, g[1] + g[3] + 90, 3, (900, g[1] + g[3] - 5)); molla(3); B, D = vera(b), vera(c); esito('fra i due quarti si muove solo il loro confine', (True, B[1] + B[3] + 8, 8 + H, A), (B[3] > 400, D[1], D[1] + D[3], vera(a)))
trascina(a, 640, 797); S.run(['xwd', '-root', '-silent', '-out', F + '/anteprima.xwd']); esito('sotto: terzo centrale', True, bool(vel()) and vera(vel()[0])[0] == 432); x('mousemove', 430, 797, d=.1); esito('fra due terzi: due terzi', True, vera(vel()[0])[2] > 800); x('key', 'Escape', d=.15); esito('Esc annulla', [], vel()); molla(); esito('e la finestra non si aggancia', True, vera(a)[2] < 700)
trascina(a, 640, 2); foto('sopra'); molla(); dormi(.3); esito('sopra: tutto lo spazio', (8, 8, 1264, H), vera(a)); trascina(a, 600, 300); molla(); esito('staccata riprende la sua misura', g0[2:], vera(a)[2:])
m = apri('Mezza'); esito('regola: posizione', (8, 8, 628, H), vera(m)); r = apri('Regolata'); q = S.run(['xdotool', 'get_desktop_for_window', r], capture_output=True, text=True).stdout.strip(); x('set_desktop', 1, d=.4); esito('regola: spazio e posizione', ('1', (644, 8, 628, H)), (q, vera(r))); esito('chi non ha regole resta libero', True, vera(apri('Uno'))[2] < 420); x('set_desktop', 0, d=.3)
k = apri('Stretta', 500); trascina(k, LA - 2, 400); molla(); g = vera(m); trascina(m, 1100, 400, 3, (g[0] + g[2] - 6, 400)); molla(3); M, K = vera(m), vera(k); esito('una vicina non scende sotto il suo minimo', (True, M[0] + M[2] + 8, 1272), (K[2] >= 500, K[0], K[0] + K[2])); foto('minimo')
mostra = lambda: S.run(['xprop', '-root', '_NET_SHOWING_DESKTOP'], capture_output=True, text=True).stdout.strip()[-1]
x('mousemove', 1000, 300); x('mousemove', 1279, 0, d=.3); esito('angolo attivo: scrivania', '1', mostra()); dormi(.5); esito('non si ripete restando li', '1', mostra()); x('mousemove', 900, 300, d=.2); x('mousemove', 1279, 0, d=.3); esito('tornandoci si', '0', mostra()); x('mousemove', 900, 300, d=.2)
trascina(m, 1279, 0); molla(); esito('trascinando in un angolo non scatta', '0', mostra())
open(FI, 'w').write(base.replace('aggancio=si', 'aggancio=no').replace('alto_destra=scrivania', 'alto_destra=nessuna')); dormi(.4); trascina(a, 2, 400); esito('spento: niente anteprima', [], vel()); molla(); x('mousemove', 1279, 0, d=.3); esito('angolo spento', '0', mostra()); x('mousemove', 700, 300)
esito('gesti', ['spazio-dopo', 'spazio-prima', 'panoramica', 'scrivania', 'niente'], [S.run([T, 'gesto', *map(str, v)], capture_output=True, text=True).stdout.strip() for v in ((-90, 10), (80, 0), (5, -70), (0, 99), (30, 30))])
def cpu(q): return sum(map(int, open(f'/proc/{q.pid}/stat').read().rsplit(')', 1)[1].split()[11:13])) * 10
z = cpu(s); dormi(8); print('ms di processore in 8 s da fermo:', cpu(s) - z); esito('servizio vivo', None, s.poll()); [q.terminate() for q in pr]; fine(s, p, wm)
