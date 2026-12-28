#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=finestre
fine=appunti,legenda,controlli,ambienti,notifiche,disposizioni,orologio
"""
from base import *
import re
H = O + '/h'; os.makedirs(H + '/.local/bin')      # una casa finta: lo schema scrive ~/.xprofile
for n in os.listdir(Q + '/build'):
    if os.path.isfile(f'{Q}/build/{n}'): os.symlink(f'{Q}/build/{n}', f'{H}/.local/bin/{n}')
E = dict(os.environ, HOME=H, VETRO_PROVA='1', VETRO_TASTIERINO='si'); K = 'xfce4-keyboard-shortcuts'
def xc(p, v=None, t='string'): S.run(['xfconf-query', '-c', K, '-p', p] + (['-n', '-t', t, '-s', v] if v else []), capture_output=True)
def tutti(): r = S.run(['xfconf-query', '-c', K, '-lv'], capture_output=True, text=True).stdout; return dict(re.split(r'\s+', l, maxsplit=1) for l in r.splitlines() if '/custom/' in l)
for g in 'commands', 'xfwm4': xc(f'/{g}/custom/override', 'true', 'bool')
for k, v in {'<Super>e': 'thunar', '<Super>Left': 'vetro-finestre sinistra', '<Primary><Alt>t': 'xterm', '<Alt>F2': 'xfce4-appfinder', 'XF86Calculator': 'mia-calcolatrice', 'XF86HomePage': 'xfce4-taskmanager', '<Primary><Alt>y': 'mio-comando'}.items(): xc('/commands/custom/' + k, v)
for k, v in {'<Primary>F2': 'workspace_2_key', '<Primary><Alt>KP_4': 'move_window_workspace_4_key', '<Primary><Alt>Up': 'up_workspace_key', '<Primary><Alt>Left': 'left_workspace_key', '<Primary><Alt>Right': 'right_workspace_key', '<Super>Tab': 'switch_window_key', '<Alt>F4': 'close_window_key'}.items(): xc('/xfwm4/custom/' + k, v)
S.run(['setxkbmap', 'it', '-option', '', '-option', 'terminate:ctrl_alt_bksp']); prima = tutti()
open(O + '/c/vetro/finestre.ini', 'w').write('[finestre]\ngap=8\nmargine=8\n'); wm = S.Popen(['xfwm4']); dormi(1); xs = S.Popen(['xfsettingsd', '--disable-wm-check', '--replace'], stderr=S.DEVNULL); dormi(1); os.environ['HOME'] = H; p = pannello(); an = S.Popen([Q + '/build/vetro-finestre', 'angoli'])
r = S.run(['bash', Q + '/tasti.sh', 'applica'], env=E, capture_output=True, text=True); print(r.stdout.strip()[-120:], r.stderr[-300:]); dormi(1.2); t = tutti()
esito('niente piu Super', [], [k for k in t if 'Super' in k]); esito('le vecchie sono sparite', (False, False, False), ('/xfwm4/custom/<Primary>F2' in t, '/xfwm4/custom/<Alt>F4' in t, '/commands/custom/<Primary><Alt>y' in t)); esito('restano il mio terminale e il tasto calcolatrice; niente doppio del gestore attivita', ('xterm', 'mia-calcolatrice', None), (t.get('/commands/custom/<Primary><Alt>t'), t.get('/commands/custom/XF86Calculator'), t.get('/commands/custom/XF86HomePage')))
GEM = dict(zip('KP_Insert KP_End KP_Down KP_Next KP_Left KP_Begin KP_Right KP_Home KP_Up KP_Page_Up'.split(), range(10))); per = {}
for k, v in t.items():
    if 'override' in k or 'startup' in k: continue
    q = k.split('/custom/')[1]; n = q.rsplit('>', 1)[-1]; per.setdefault((k.split('/')[1], v), set()).add(q.replace(n, f'KP_{GEM[n]}') if n in GEM else q)
esito('un solo tasto per azione', {}, {k: v for k, v in per.items() if len(v) > 1})
spento = lambda: 'Terminate' not in S.run(['xmodmap', '-pke'], capture_output=True, text=True).stdout; esito('Ctrl+Alt+Backspace spento', True, attendi(spento, 2)); S.run(['setxkbmap', 'it', '-option', 'terminate:ctrl_alt_bksp']); esito('e resta spento se la tastiera si ricarica', True, attendi(spento, 2)); dormi(1)
import collections; esito('nessun tasto assegnato due volte', [], [k for k, n in collections.Counter(k.split('/custom/')[1] for k in t if 'startup' not in k and 'override' not in k).items() if n > 1])
def tasto(t, *m, d=.55):
    for k in m: x('keydown', k, d=.02)
    x('keydown', t, d=.04); x('keyup', t, d=.02)
    for k in reversed(m): x('keyup', k, d=.02)
    dormi(d)
CA = ('ctrl', 'alt'); pr = []
def apri(n): pr.append(S.Popen(['python3', '-c', f"import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk; w=Gtk.Window(title='{n}',decorated=False); w.set_default_size(300,200); w.show_all(); Gtk.main()"])); attendi(lambda: finestre(f'^{n}$'), 6); dormi(.5); return finestre(f'^{n}$')[0]
a = apri('Uno'); g0 = geo(a); W = 1280 - 8
def vicino(n, att, w=None): v = geo(w or a); esito(n, True, all(abs(i - j) <= 6 for i, j in zip(v, att) if j is not None)) if all(abs(i - j) <= 6 for i, j in zip(v, att) if j is not None) else esito(n, att, v)
for num in True, False:
    st = 'on' in re.search(r'Num Lock:\s+(\w+)', S.run(['xset', 'q'], capture_output=True, text=True).stdout).group(1)
    if st != num: x('key', 'Num_Lock', d=.3)
    e = ' (BlocNum)' if num else ' (senza)'
    tasto(87 and 'KP_7', *CA) if 0 else None
    # i tasti si premono per posizione fisica, come fa una mano
    def pos(c, *m): tasto(str(c), *m)
    pos(79, *CA); vicino('7 alto a sinistra' + e, (8, 8, 628, None)); pos(83, *CA); vicino('4 meta' + e, (8, 8, 628, None)); pos(83, *CA); vicino('4 un terzo' + e, (8, 8, 416, None)); pos(83, *CA); vicino('4 due terzi' + e, (8, 8, 840, None)); pos(83, *CA); vicino('4 di nuovo meta' + e, (8, 8, 628, None))
    pos(85, *CA); vicino('6 meta destra' + e, (644, 8, 628, None)); pos(85, *CA); vicino('6 un terzo' + e, (856, 8, 416, None)); pos(84, *CA); vicino('5 centro' + e, (261, None, 758, None)); pos(84, *CA); vicino('5 terzo centrale' + e, (432, 8, 416, None))
    pos(104, *CA); vicino('Invio tutto' + e, (8, 8, 1264, None)); pos(90, *CA); vicino('0 com era' + e, g0)
b = apri('Due'); tasto('85', *CA); S.run(['xdotool', 'windowactivate', '--sync', a]); tasto('83', *CA); ris = S.run(['xrandr'], capture_output=True, text=True).stdout
tasto('86', *CA); ga, gb = geo(a), geo(b); print(ga, gb); esito('+ allarga e la vicina si stringe', (True, 8, 1272), (ga[2] > 650, gb[0] - ga[0] - ga[2], gb[0] + gb[2])); tasto('82', *CA); tasto('82', *CA); ga, gb = geo(a), geo(b); esito('- stringe e la vicina cresce', (True, 8, 1272), (ga[2] < 610, gb[0] - ga[0] - ga[2], gb[0] + gb[2])); esito('risoluzione intatta', ris, S.run(['xrandr'], capture_output=True, text=True).stdout)
S.run(['xdotool', 'windowactivate', '--sync', a]); S.run(['wmctrl', '-i', '-r', a, '-b', 'add,maximized_vert,maximized_horz']); dormi(.5); tasto('82', *CA, d=.8); v = geo(a); esito('- su una massimizzata', True, 1100 < v[2] < 1250); S.run(['xdotool', 'windowactivate', '--sync', b]); tasto('104', *CA); tasto('85', *CA); S.run(['xdotool', 'windowactivate', '--sync', a]); tasto('83', *CA)
for i in range(20): tasto('86', *CA, d=.08)
dormi(.4); ga, gb = geo(a), geo(b); esito('+ tenuto premuto si ferma al minimo della vicina', (8, 1272, True), (gb[0] - ga[0] - ga[2], gb[0] + gb[2], 100 <= gb[2] < 330))
def sp(): return int(S.run(['xdotool', 'get_desktop'], capture_output=True, text=True).stdout)
def di(w): return int(S.run(['xdotool', 'get_desktop_for_window', w], capture_output=True, text=True).stdout)
tasto('Right', *CA); esito('freccia: spazio dopo', 1, sp()); tasto('Left', *CA); esito('freccia: spazio prima', 0, sp()); S.run(['xdotool', 'windowactivate', '--sync', a]); tasto('Right', 'ctrl', 'shift', 'alt'); esito('con Maiusc porta la finestra', (1, 1), (sp(), di(a))); tasto('Left', 'ctrl', 'shift', 'alt'); esito('e la riporta', (0, 0), (sp(), di(a)))
tasto('11', 'ctrl'); esito('Ctrl+2', 1, sp()); tasto('13', 'ctrl'); esito('Ctrl+4', 3, sp()); tasto('10', 'ctrl'); esito('Ctrl+1', 0, sp())
tasto('Up', *CA); esito('su: tutte le finestre', 1, len(finestre('^vetro-panoramica$'))); foto('su'); x('key', 'Escape', d=.4)
tasto('Down', *CA); esito('giu: scrivania', '1', S.run('xprop -root _NET_SHOWING_DESKTOP', shell=True, capture_output=True, text=True).stdout.split()[-1]); tasto('Down', *CA)
z = apri('Tre'); S.run(['xdotool', 'windowactivate', '--sync', z]); tasto('61', 'alt', d=.8); esito('Alt+- chiude', [], finestre('^Tre$'))
for k, n in ('v', 'appunti'), ('n', 'notifiche'), ('c', 'controlli'), ('a', 'ambienti'), ('h', 'legenda'):
    tasto(k, *CA, d=.7); esito(f'lettera {k}: {n}', 1, len(fogli())); foto(n) if n == 'legenda' else None; x('key', 'Escape', d=.35)
tasto('n', 'ctrl', 'shift', 'alt'); dormi(.3); esito('Maiusc+N: non disturbare', True, 'silenzio=1' in open(O + '/d/vetro/stato.ini').read().replace(' ', ''))
open(O + '/c/vetro/ambienti.ini', 'w').write('[Prova]\nposizione=alto\n'); dormi(.6); tasto('10', *CA, d=1); esito('1: ambiente', True, geo(finestre('^vetro-pannello$')[0])[1] < 100); tasto('19', *CA, d=1); esito('0: di base', True, geo(finestre('^vetro-pannello$')[0])[1] > 600)
print('disposizioni:', [k for k in t if '--disposizione' in t[k]])
tasto('i', *CA, d=1.5); esito('I: impostazioni', True, bool(x('search', '--onlyvisible', '--class', 'vetro-impostazioni', d=0))); foto('imp'); S.run(['pkill', '-f', Q + '/build/vetro-pannello --preferenze']); S.run(['pkill', '-f', H + '/.local/bin/vetro-pannello --preferenze'])
r = S.run(['bash', Q + '/tasti.sh', 'annulla'], env=E, capture_output=True, text=True); print(r.stdout[-80:], r.stderr[-200:]); dormi(.5); d = tutti(); esito('annulla: tutto come prima', prima, d); esito('+ e - spenti', False, 'tasti_misura' in open(O + '/c/vetro/finestre.ini').read()); esito('xprofile pulito', False, os.path.exists(H + '/.xprofile')); E['VETRO_TASTIERINO'] = 'no'; S.run(['bash', Q + '/tasti.sh', 'applica'], env=E, capture_output=True); dormi(1.2); t = tutti(); esito('portatile: meta sulle frecce, + e - normali', (True, False, True, True), ('/commands/custom/<Shift><Alt>Left' in t, '/commands/custom/<Primary><Alt>KP_4' in t, '/commands/custom/<Primary><Alt>minus' in t, 'tasti_misura=no' in open(O + '/c/vetro/finestre.ini').read()))
S.run(['xdotool', 'windowactivate', '--sync', a]); tasto('84', *CA); tasto('Left', 'alt', 'shift'); vicino('Alt+Maiusc+sinistra', (8, 8, 628, None)); g1 = geo(a)[2]; tasto('35', *CA); esito('+ della tastiera normale', True, geo(a)[2] > g1 + 20); tasto('61', *CA); vicino('- della tastiera normale', (8, 8, 628, None))
esito('mai caduto', None, p.poll()); [q.terminate() for q in pr]; fine(p, wm, xs, an)
