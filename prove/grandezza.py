#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu,lanciatori | spazi
centro=finestre
fine=volume,controlli,ambienti | sistema | disposizioni,appunti,legenda,meteo,orologio,notifiche | sessione
[lanciatori]
applicazioni=thunar
"""
from base import *      # VETRO_MISURA=3840x2160 prove/isola.sh grandezza
L, A = [int(v) for v in S.run(['xdotool', 'getdisplaygeometry'], capture_output=True, text=True).stdout.split()]; auto = {1080: 1, 800: 1, 1440: 1.15, 2160: 1.4}[A]
wm = S.Popen(['xfwm4']); dormi(1); p = pannello(); alto = lambda: geo(finestre('^vetro-pannello$')[0])[3]
esito('spessore adatto allo schermo', int(38 * auto + .5), alto()); foto('barra')
def misura(n): az(n, .7); r = [geo(w) for w in fogli()]; foto(n); az(n, .3); return r
for n in 'menu', 'controlli', 'legenda', 'calendario', 'appunti', 'notifiche', 'ambienti', 'disposizioni', 'meteo':
    r = misura(n); esito(f'{n}: dentro lo schermo', True, len(r) == 1 and r[0][0] >= 0 and r[0][1] >= 0 and r[0][0] + r[0][2] <= L and r[0][1] + r[0][3] <= A - alto())
S.run([P, '--volume-su'], stderr=S.DEVNULL); S.run(['notify-send', '-i', 'dialog-information', 'Titolo di prova', 'Il testo di un avviso, abbastanza lungo da andare a capo una volta']); dormi(.6); foto('avviso')
pr = []
for n in 'Uno', 'Due', 'Tre': pr.append(S.Popen(['python3', '-c', f"import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk; w=Gtk.Window(title='{n}'); w.set_default_size(500,300); w.show_all(); Gtk.main()"])); attendi(lambda: finestre(f'^{n}$'), 6); dormi(.4)
az('panoramica', .9); foto('panoramica'); prima = S.run(['xdotool', 'getactivewindow', 'getwindowname'], capture_output=True, text=True).stdout; x('key', 'Escape', d=.4); esito('panoramica aperta e chiusa', ('vetro-panoramica\n', []), (prima, finestre('^vetro-panoramica$')))
x('keydown', 'alt', d=.05); S.Popen([P, '--finestra-dopo']); dormi(.8); foto('alt'); w = finestre('^vetro-alt-tab$'); g = geo(w[0]) if w else (0,) * 4; esito('Alt+Tab al centro', True, bool(w) and abs(g[0] + g[2] / 2 - L / 2) < 3)
f = auto; t3 = g[0] + (22 + 2 * (232 + 24) + 100) * f; x('mousemove', int(t3), int(g[1] + 80 * f), d=.2); x('click', 1, d=.4); x('keyup', 'alt', d=.3); esito('clic sulla terza miniatura', 'Uno', S.run(['xdotool', 'getactivewindow', 'getwindowname'], capture_output=True, text=True).stdout.strip())
open(INI, 'a').write('[aspetto]\ningrandimento=200\n'); dormi(1); esito('200 %, subito', 76, alto()); foto('doppio'); ini('ingrandimento=200', 'ingrandimento=80'); esito('80 %', 30, alto()); ini('ingrandimento=80', 'ingrandimento=0'); esito('di nuovo automatico', int(38 * auto + .5), alto())
q = S.Popen([P, '--preferenze', 'aspetto']); attendi(lambda: x('search', '--onlyvisible', '--class', 'vetro-impostazioni', d=0), 8); dormi(1.2); foto('impostazioni'); q.terminate(); q.wait(5); esito('mai caduto', None, p.poll()); [z.terminate() for z in pr]; fine(p, wm)
