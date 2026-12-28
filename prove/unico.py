#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=orologio
"""
from base import *      # dalle Impostazioni un'azione non resta mai con due tasti
import re
K = 'xfce4-keyboard-shortcuts'; H = os.environ['HOME'] + '/.local/bin/'
def xc(p, v): S.run(['xfconf-query', '-c', K, '-p', p, '-n', '-t', 'string', '-s', v])
def di(v): return sorted(l.split()[0].split('/custom/')[1] for l in S.run(['xfconf-query', '-c', K, '-lv'], capture_output=True, text=True).stdout.splitlines() if '/custom/' in l and l.endswith(' ' + v))
for g in 'commands', 'xfwm4': S.run(['xfconf-query', '-c', K, '-p', f'/{g}/custom/override', '-n', '-t', 'bool', '-s', 'true'])
for k in '<Alt>minus', '<Alt>F4': xc('/xfwm4/custom/' + k, 'close_window_key')
for k in '<Primary><Alt>KP_7', '<Primary><Alt>KP_Home': xc('/commands/custom/' + k, H + 'vetro-finestre alto-sinistra')
wm = S.Popen(['xfwm4']); dormi(1); q = S.Popen([P, '--preferenze', 'scorciatoie']); cerca = lambda: [w for w in x('search', '--onlyvisible', '--class', 'vetro-impostazioni', d=0) if geo(w)[2] > 300]; attendi(cerca, 8); dormi(1); w = cerca()[0]; x('windowmove', w, 0, 0, d=.1); x('windowsize', w, 1100, 760, d=.6); foto('prima')
def premi(y, *tasti):
    clic(X, y, d=.8); [x('keydown', t, d=.05) for t in tasti]; [x('keyup', t, d=.05) for t in reversed(tasti)]; dormi(.9)
Y = int(os.environ.get('RIGA', 283)); X = 628; premi(Y, 'alt', 'F5'); foto('dopo'); esito('chiudi: resta solo il nuovo', ['<Alt>F5'], di('close_window_key'))
premi(Y, 'alt', 'KP_7'); esito('il tastierino di un altro tipo', 1, len(di('close_window_key'))); premi(Y, 'BackSpace'); esito('Backspace toglie', [], di('close_window_key')); premi(Y, 'alt', 'minus'); esito('e il + lo rimette', ['<Alt>minus'], di('close_window_key'))
premi(Y, 'ctrl', 'alt', '79'); dormi(.5); foto('occupata'); clic(675, 477, d=.8); esito('tasto gia preso: sostituito, compreso il gemello senza BlocNum', (['<Primary><Alt>KP_7'], []), (di('close_window_key'), di(H + 'vetro-finestre alto-sinistra')))
def cerca_t(t): clic(500, 137, d=.2); x('key', 'ctrl+a', d=.05); x('type', t, d=.7)
cerca_t('spazio 7'); foto('spazio7'); X = 404; premi(280, 'ctrl', '7'); esito('spazio 7, trovato cercando', ['<Primary>7'], di('workspace_7_key')); foto('spazio7-dopo')
cerca_t('zzz'); foto('niente'); cerca_t('personali'); foto('personali'); clic(1020, 188, d=.6); foto('miei'); clic(320, 285, d=.8); foto('nuovo'); x('type', 'mio-programma --prova', d=.2); x('key', 'Return', d=.8); [x('keydown', k, d=.05) for k in ('ctrl', 'alt', 'y')]; [x('keyup', k, d=.05) for k in ('y', 'alt', 'ctrl')]; dormi(.9); foto('miei-dopo'); esito('un comando personale', ['<Primary><Alt>y'], di('mio-programma --prova')); q.terminate(); q.wait(5); fine(wm)
