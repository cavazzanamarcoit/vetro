#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=finestre
fine=orologio
"""
from base import *
PR = O + '/f.py'; open(PR, 'w').write('''import sys, gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk, GLib, Gdk
n, k = sys.argv[1:3]; GLib.set_prgname(n); Gdk.set_program_class(n); w = Gtk.Window(title=n); a = Gtk.DrawingArea(); w.add(a); r = Gdk.RGBA(); r.parse(k); a.connect('draw', lambda q, c: (Gdk.cairo_set_source_rgba(c, r), c.paint())); w.set_default_size(500, 320); w.show_all(); w.connect('destroy', Gtk.main_quit); Gtk.main()''')
def id(n): r = [w for w in x('search', '--class', f'^{n}$', d=0) if geo(w)[2] > 20]; return r[0] if r else None
def attiva(): return S.run(['xdotool', 'getactivewindow', 'getwindowname'], capture_output=True, text=True).stdout.strip()
def alt(): return finestre('^vetro-alt-tab$')
wm = S.Popen(['xfwm4']); dormi(1); p = pannello(); pr = []
for n, k in {'Rosso': 'red', 'Verde': 'green', 'Blu': 'blue', 'Giallo': 'yellow'}.items(): pr.append(S.Popen(['python3', PR, n, k])); attendi(lambda: id(n), 6); dormi(.4)
def ordine(*n):
    for i in n: x('windowactivate', '--sync', id(i), d=.25)
ordine('Rosso', 'Verde', 'Blu'); az('finestra-dopo', .3); esito('tocco veloce: la finestra di prima, senza barretta', ('Verde', []), (attiva(), alt())); az('finestra-dopo', .3); esito('e di nuovo indietro', 'Blu', attiva())
x('keydown', 'alt'); az('finestra-dopo', .35); esito('con Alt premuto compare', 1, len(alt())); foto('barretta'); x('key', '--clearmodifiers', 'Tab') if 0 else None; x('keydown', 'Tab', d=.05); x('keyup', 'Tab', d=.1); foto('due'); x('keyup', 'alt', d=.35); esito('Tab avanza, il rilascio sceglie', ('Rosso', []), (attiva(), alt()))
x('keydown', 'alt'); az('finestra-prima', .3); x('keyup', 'alt', d=.35); esito('indietro: la piu lontana', 'Giallo', attiva())
ordine('Verde', 'Blu'); x('keydown', 'alt'); az('finestra-dopo', .25); az('finestra-dopo', .1); az('finestra-dopo', .2); x('keyup', 'alt', d=.35); esito('comandi ripetuti avanzano', 'Rosso', attiva())
ordine('Blu', 'Verde'); x('keydown', 'alt'); az('finestra-dopo', .3); x('keydown', 'Escape'); x('keyup', 'Escape'); esito('Esc annulla', [], alt()); x('keyup', 'alt', d=.3); esito('e non cambia nulla', 'Verde', attiva())
x('keydown', 'alt'); az('finestra-dopo', .35); g = geo(alt()[0]); clic(g[0] + 22 + 232 * 2 + 48 + 80, g[1] + 80, d=.4); x('keyup', 'alt', d=.2); esito('clic su una miniatura', True, attiva() in ('Giallo', 'Rosso') and not alt())
ordine('Rosso', 'Verde'); x('windowminimize', id('Rosso'), d=.3); x('keydown', 'alt'); az('finestra-prima', .3); foto('ridotta'); x('keyup', 'alt', d=.4); esito('le ridotte in fondo, e tornano', 'Rosso', attiva()); x('set_desktop_for_window', id('Blu'), 1, d=.3)
x('keydown', 'alt'); az('finestra-dopo', .3); w3 = geo(alt()[0])[2]; esito('solo questo spazio', 44 + 3 * 232 + 48, w3); pr[1].terminate(); dormi(.4); esito('una si chiude nel frattempo', 44 + 2 * 232 + 24, geo(alt()[0])[2]); x('keyup', 'alt', d=.3)
t = time.time(); x('keydown', 'alt', d=0); S.run([P, '--finestra-dopo'], stderr=S.DEVNULL); attendi(alt, 2); print('ms alla barretta:', int((time.time() - t) * 1000)); x('keyup', 'alt', d=.3); ordine('Giallo', 'Rosso'); p.terminate(); p.wait(5); az('finestra-dopo', .3); esito('senza pannello funziona lo stesso', 'Giallo', attiva()); p = pannello(); esito('pannello vivo', None, p.poll()); [q.terminate() for q in pr]; fine(p, wm)
