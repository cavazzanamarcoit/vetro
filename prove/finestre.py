#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=finestre
fine=orologio
"""
from base import *
gi.require_version('GdkPixbuf', '2.0'); from gi.repository import GdkPixbuf
PR = O + '/f.py'; open(PR, 'w').write('''import sys, gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk, GLib, Gdk
n, k = sys.argv[1:3]; GLib.set_prgname(n); Gdk.set_program_class(n); w = Gtk.Window(title=n); a = Gtk.DrawingArea(); w.add(a); r = Gdk.RGBA(); r.parse(k); a.connect('draw', lambda q, c: (Gdk.cairo_set_source_rgba(c, r), c.paint())); w.set_default_size(500, 320); w.show_all(); w.connect('destroy', Gtk.main_quit); Gtk.main()''')
def pix(a, b): p = Gdk.pixbuf_get_from_window(Gdk.get_default_root_window(), int(a), int(b), 1, 1); return tuple(p.get_pixels()[:3])
def vicino(a, b): return all(abs(p - q) < 14 for p, q in zip(a, b))
def id(n): r = [w for w in x('search', '--class', f'^{n}$', d=0) if geo(w)[2] > 20]; return r[0] if r else None
def attiva(): return S.run(['xdotool', 'getactivewindow', 'getwindowname'], capture_output=True, text=True).stdout.strip()
def mini(): return finestre('^vetro-miniatura$')
def pan(): return finestre('^vetro-panoramica$')
wm = S.Popen(['xfwm4']); dormi(1); p = pannello(); C = {'Rosso': (255, 0, 0), 'Verde': (0, 200, 0), 'Blu': (0, 0, 255)}; pr = []
for n, k in C.items(): pr.append(S.Popen(['python3', PR, n, 'rgb(%d,%d,%d)' % k])); attendi(lambda: id(n), 6); dormi(.3)
dormi(1.9); g = geo(finestre('^vetro-pannello$')[0]); y = g[1] + g[3] / 2; foto('pannello'); im = GdkPixbuf.Pixbuf.new_from_file(F + '/pannello.png')
X = {'Rosso': g[0] + 24, 'Verde': g[0] + 58, 'Blu': g[0] + 100}      # icone di 18 piu i margini
def passa(n): x('mousemove', 640, 300, d=.3); x('mousemove', int(X[n]), int(y), d=.35)
def centro(): m = geo(mini()[0]); return pix(m[0] + m[2] / 2, m[1] + m[3] / 2 + 15)
for n in C: passa(n); m = mini(); esito('miniatura ' + n, True, bool(m) and vicino(centro(), C[n])); foto('mini-' + n)
x('mousemove', 640, 300, d=.4); esito('via il cursore, via la miniatura', [], mini())
x('windowminimize', id('Rosso')); dormi(.3); passa('Rosso'); esito('ridotta: ultima immagine', True, bool(mini()) and vicino(centro(), C['Rosso'])); m = geo(mini()[0]); clic(m[0] + 80, m[1] + 80, d=.4); esito('clic la riporta', ('Rosso', []), (attiva(), mini()))
x('windowactivate', id('Blu')); dormi(.5); passa('Verde'); m = geo(mini()[0]); x('mousemove', m[0] + 60, m[1] + m[3] - 30, d=.35); esito('resta aperta andandoci sopra', 1, len(mini())); clic(m[0] + m[2] - 28, m[1] + 26, d=.6); esito('la X chiude la finestra', None, id('Verde')); pr.append(S.Popen(['python3', PR, 'Verde', 'rgb(0,200,0)'])); attendi(lambda: id('Verde'), 6); dormi(.6)
x('windowactivate', id('Blu')); dormi(1.8); x('windowactivate', id('Rosso')); dormi(1.8); x('set_desktop_for_window', id('Blu'), 1); x('windowactivate', id('Rosso')); x('windowactivate', id('Verde')); dormi(.4); x('mousemove', 640, 790)
t = time.time(); S.run([P, '--panoramica'], stderr=S.DEVNULL); attendi(pan, 3); print('ms panoramica:', int((time.time() - t) * 1000)); dormi(.5); foto('panoramica'); im = GdkPixbuf.Pixbuf.new_from_file(F + '/panoramica.png'); px = im.get_pixels(); st, nc = im.get_rowstride(), im.get_n_channels(); tinte = {tuple(px[b * st + a * nc:b * st + a * nc + 3]) for b in range(100, 780, 15) for a in range(60, 1220, 15)}; esito('ci sono tutte, anche di altri spazi', [True] * 3, [any(vicino(q, k) for q in tinte) for k in C.values()])
x('key', 'Return', d=.5); esito('Invio subito: la finestra di prima', ('Rosso', []), (attiva(), pan())); az('panoramica', .5); x('type', 'blu', d=.3); foto('filtro'); x('key', 'Return', d=.6); esito('scrivere filtra e Invio cambia anche spazio', 'Blu', attiva()); az('panoramica', .4); x('key', 'Right'); x('key', 'Right'); x('key', 'Left'); foto('frecce'); x('key', 'Escape', d=.3); esito('Esc chiude', [], pan())
az('panoramica', .4); az('panoramica', .4); esito('lo stesso tasto chiude', [], pan()); az('panoramica', .4); x('type', 'rosso'); x('key', 'Delete', d=.6); esito('Canc chiude la finestra', None, id('Rosso')); x('key', 'BackSpace'); x('key', 'Escape'); x('key', 'Escape', d=.3)
passa('Rosso'); ini('fine=orologio', 'fine=orologio\n[finestre]\nanteprime=no'); esito('ricarica con la miniatura aperta', None, p.poll()); esito('opzione: niente miniature', [], (passa('Rosso'), mini())[1]); x('mousemove', 640, 300)
[q.terminate() for q in pr]; dormi(.5); az('panoramica', .4); foto('vuota'); x('key', 'Escape'); a = S.run(['ps', '-o', 'cputime=', '-p', str(p.pid)], capture_output=True, text=True).stdout.strip(); print('processore usato dal pannello:', a); esito('il pannello non è mai caduto', None, p.poll()); fine(p, wm)
