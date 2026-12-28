#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=disposizioni,notifiche,orologio
"""
from base import *
os.environ['HOME'] = O + '/casa'; A = O + '/d/applications'; os.makedirs(A, exist_ok=True); PR = O + '/finta.py'
open(PR, 'w').write('''import sys, gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk, GLib, Gdk
n = sys.argv[1]; GLib.set_prgname(n); Gdk.set_program_class(n); w = Gtk.Window(title='Titolo segreto di ' + n); w.set_default_size(300, 200)
if n == 'Conbarra': w.set_titlebar(Gtk.HeaderBar(title='x'))
if n == 'Testarda': GLib.timeout_add(200, lambda: w.resize(500, 400))
w.show_all(); w.connect('destroy', Gtk.main_quit); Gtk.main()''')
for n in ('Alfa', 'Conbarra', 'Testarda'): open(f'{A}/{n.lower()}.desktop', 'w').write(f'[Desktop Entry]\nType=Application\nName={n}\nExec=python3 {PR} {n}\nStartupWMClass={n}\n')
def id(n): r = x('search', '--class', f'^{n}$', d=0); r = [w for w in r if geo(w)[2] > 20]; return r
def vis(w):
    i = S.run(['xwininfo', '-id', w], capture_output=True, text=True).stdout; X, Y, W, H = (int(i.split(k)[1].split()[0]) for k in ('Absolute upper-left X:', 'Absolute upper-left Y:', 'Width:', 'Height:')); t = S.run(['xprop', '-id', w, '_NET_FRAME_EXTENTS', '_GTK_FRAME_EXTENTS'], capture_output=True, text=True).stdout
    for l in t.splitlines():
        if '=' not in l: continue
        a, b, c, d = map(int, l.split('=')[1].split(',')); s = -1 if '_GTK' in l else 1; X -= s * a; Y -= s * c; W += s * (a + b); H += s * (c + d)
    return X, Y, W, H
def vicini(a, b): return all(abs(p - q) <= 2 for p, q in zip(a, b))
def spazio(w): return int(S.run(['xprop', '-id', w, '_NET_WM_DESKTOP'], capture_output=True, text=True).stdout.split('=')[1])
wm = S.Popen(['xfwm4']); dormi(1); p = pannello(); K = {'Alfa': (20, 30, 500, 300), 'Conbarra': (540, 40, 420, 500), 'Testarda': (60, 380, 380, 260)}; pr = {n: S.Popen(['python3', PR, n]) for n in K}; attendi(lambda: all(id(n) for n in K)); dormi(.7)
for n, r in K.items(): S.run([Q + '/build/vetro-finestre', 'riquadro', *map(str, r), id(n)[0]])
dormi(.4); esito('riquadro esatto', [], [(n, vis(id(n)[0])) for n in K if not vicini(vis(id(n)[0]), K[n])]); x('set_desktop_for_window', id('Testarda')[0], 1); dormi(.3); foto('prima')
az('disposizioni'); foto('vuoto'); x('type', 'lavoro'); x('key', 'Return', d=.4); foto('salvata'); f = open(O + '/c/vetro/disposizioni.ini').read(); esito('salvate tre finestre', 3, f.count('finestra')); esito('senza titoli', False, 'segreto' in f); x('key', 'Escape'); prima = {n: vis(id(n)[0]) for n in K}
for n in K: S.run([Q + '/build/vetro-finestre', 'riquadro', '300', '200', '300', '200', id(n)[0]])
x('set_desktop_for_window', id('Alfa')[0], 2); dormi(.3); az('disposizione-1', 1.2); esito('rimette quelle aperte', [], [(n, vis(id(n)[0]), prima[n]) for n in K if not vicini(vis(id(n)[0]), prima[n])]); esito('nel loro spazio', [0, 0, 1], [spazio(id(n)[0]) for n in K]); esito('senza aprirne altre', [1, 1, 1], [len(id(n)) for n in K])
for q in pr.values(): q.terminate()
dormi(.6); az('disposizione-1', .5); esito('riapre quelle chiuse', True, attendi(lambda: all(id(n) for n in K), 6)); dormi(1.4); x('set_desktop', 0); foto('riaperte'); esito('al loro posto, anche chi si rimpicciolisce da sé', [], [(n, vis(id(n)[0]), prima[n]) for n in K if not vicini(vis(id(n)[0]), prima[n])]); esito('e nel loro spazio', [0, 0, 1], [spazio(id(n)[0]) for n in K])
S.run(['wmctrl', '-i', '-r', id('Alfa')[0], '-b', 'add,maximized_vert,maximized_horz']) if S.run(['which', 'wmctrl'], capture_output=True).returncode == 0 else x('windowactivate', id('Alfa')[0]) or x('key', 'alt+F10'); dormi(.4); az('disposizioni'); g = geo(fogli()[0]); clic(g[0] + g[2] - 63, g[1] + 62, d=.4); foto('aggiornata'); x('key', 'Escape'); esito('ricorda anche le massimizzate', True, '|M' in open(O + '/c/vetro/disposizioni.ini').read())
os.remove(A + '/conbarra.desktop'); [S.run(['xdotool', 'windowkill', w]) for n in K for w in id(n)]; dormi(1.2); az('disposizione-1', 2.2); esito('programma sparito: avvisa e apre gli altri', (1, 1, 1), (len(finestre('^vetro-avviso$')), len(id('Alfa')), len(id('Testarda')))); foto('manca')
az('disposizioni'); g = geo(fogli()[0]); clic(g[0] + g[2] - 28, g[1] + 62, d=.3); foto('sicuro'); esito('eliminare chiede conferma', True, '[lavoro]' in open(O + '/c/vetro/disposizioni.ini').read()); clic(g[0] + g[2] - 28, g[1] + 62, d=.3); esito('poi elimina', False, '[lavoro]' in open(O + '/c/vetro/disposizioni.ini').read()); x('key', 'Escape'); az('disposizione-3'); esito('il pannello non è mai caduto', None, p.poll())
[S.run(['xdotool', 'windowkill', w]) for n in K for w in id(n)]; fine(p, wm)
