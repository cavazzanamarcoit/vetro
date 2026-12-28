#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=finestre
fine=ambienti,orologio
"""
from base import *
def xc(*a): return S.run(['xfconf-query', '-c', 'xfce4-keyboard-shortcuts', *a], capture_output=True, text=True).stdout.strip()
for g in 'commands', 'xfwm4': xc('-p', f'/{g}/custom/override', '-n', '-t', 'bool', '-s', 'true')      # senza, XFCE ignora le voci personalizzate
for k, v in {'Tab': 'cycle_windows_key', '<Shift>Tab': 'cycle_reverse_windows_key', 'F4': 'close_window_key'}.items(): xc('-p', '/xfwm4/custom/<Alt>' + k, '-n', '-t', 'string', '-s', v)
wm = S.Popen(['xfwm4']); dormi(1.2); xc('-p', '/xfwm4/custom/<Alt>Tab', '-r'); xc('-p', '/xfwm4/custom/<Alt><Shift>Tab', '-r'); dormi(1)
xc('-p', '/commands/custom/<Alt>Tab', '-n', '-t', 'string', '-s', P + ' --finestra-dopo'); xc('-p', '/commands/custom/<Shift><Alt>ISO_Left_Tab', '-n', '-t', 'string', '-s', P + ' --finestra-prima'); xc('-p', '/commands/custom/<Super>m', '-n', '-t', 'string', '-s', P + ' --ambienti')
xs = S.Popen(['xfsettingsd', '--disable-wm-check', '--replace'], stderr=S.DEVNULL); dormi(1.5); p = pannello(); pr = []
for n in 'Uno', 'Due', 'Tre', 'Quattro': pr.append(S.Popen(['python3', '-c', f"import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk; w=Gtk.Window(title='{n}'); w.set_default_size(400,300); w.show_all(); Gtk.main()"])); attendi(lambda: finestre(f'^{n}$'), 6); dormi(.4)
def attiva(): return S.run(['xdotool', 'getactivewindow', 'getwindowname'], capture_output=True, text=True).stdout.strip()
def alt(): return finestre('^vetro-alt-tab$')
def tocca(t, d=.12): x('keydown', t, d=.05); x('keyup', t, d=d)
esito('parte da Quattro', 'Quattro', attiva()); x('keydown', 'alt', d=.05); tocca('Tab', 0); x('keyup', 'alt', d=.5); esito('Alt+Tab vero, veloce', ('Tre', []), (attiva(), alt()))
x('keydown', 'alt', d=.05); tocca('Tab', .3); esito('tenendo Alt', 1, len(alt())); tocca('Tab'); tocca('Tab'); x('keyup', 'alt', d=.4); esito('tre Tab', ('Uno', []), (attiva(), alt()))
x('keydown', 'alt', d=.05); tocca('Tab', .3); tocca('Tab'); x('keydown', 'shift', d=.03); tocca('Tab'); x('keyup', 'shift', d=.05); x('keyup', 'alt', d=.4); esito('Maiusc torna indietro', 'Tre', attiva())
x('keydown', 'alt', d=.05); x('keydown', 'shift', d=.05); tocca('Tab', .3); x('keyup', 'shift', d=.05); x('keyup', 'alt', d=.4); esito('Alt+Maiusc+Tab: la piu lontana', ('Due', []), (attiva(), alt()))
x('keydown', 'alt', d=.05); x('keydown', 'Tab', d=1.2); x('keyup', 'Tab', d=.1); esito('Tab tenuto premuto: scorre e non si blocca', 1, len(alt())); tocca('Escape'); x('keyup', 'alt', d=.3); esito('Esc', ('Due', []), (attiva(), alt()))
x('keydown', 'super', d=.05); tocca('m', .05); x('keyup', 'super', d=.5); esito('Super+M: ambienti', 1, len(fogli())); esito('mai caduto', None, p.poll()); [q.terminate() for q in pr]; fine(p, wm, xs)
