#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu
fine=ambienti,orologio
"""
from base import *
open(O + '/c/vetro/ambienti.ini', 'w').write('[Studio]\nicona=starred-symbolic\nposizione=alto\ntasto:<Super>x=commands|@vetro-pannello --menu\n'); open(O + '/c/vetro/regole.ini', 'w').write('[regole]\nfirefox=2|sinistra\nthunar=0|centro\n')
def legge(f): return open(f'{O}/c/vetro/{f}.ini').read().replace(' = ', '=')
def tile(): return S.run(['xfconf-query', '-c', 'xfwm4', '-p', '/general/tile_on_move'], capture_output=True, text=True).stdout.strip()
def prova(pg, w):
    if pg == 'finestre':
        clic(400, 674, d=.3); x('type', 'gimp', d=.2); clic(905, 674, d=.8); esito('regola nuova', True, 'gimp=0|' in legge('regole')); clic(962, 257, d=.9); esito('aggancio spento: torna quello di XFCE', (True, 'true'), ('aggancio=no' in legge('finestre'), tile())); clic(962, 257, d=.9); esito('riacceso', 'false', tile())
    if pg == 'angoli': clic(922, 169, d=.4); x('key', 'Down', d=.1); x('key', 'Return', d=.8); esito('angolo scelto', 'angolo_alto_sinistra=panoramica' in legge('finestre'), True)
    if pg == 'ambienti':
        esito('aprire non cambia nulla', True, 'posizione=alto\ntasto:<Super>x' in legge('ambienti')); clic(918, 487, d=.4)
        for i in range(6): x('key', 'Down', d=.05)
        x('key', 'Return', d=.8); esito('spazi scelti', True, 'spazi=6' in legge('ambienti')); clic(305, 186, d=1.6); esito('attivato da qui', '6', S.run(['xfconf-query', '-c', 'xfwm4', '-p', '/general/workspace_count'], capture_output=True, text=True).stdout.strip()); foto('attivato')
S.run(['xfconf-query', '-c', 'xfwm4', '-p', '/general/tile_on_move', '-n', '-t', 'bool', '-s', 'false']); wm = S.Popen(['xfwm4']); dormi(1); p = pannello()
for pg in ('aspetto', 'finestre', 'angoli', 'ambienti'):
    q = S.Popen([P, '--preferenze', pg]); cerca = lambda: [w for w in x('search', '--onlyvisible', '--class', 'vetro-impostazioni', d=0) if geo(w)[2] > 300]; attendi(cerca, 8); dormi(.9); r = cerca(); w = r[0] if r else None; esito('si apre: ' + pg, True, bool(w))
    if w: x('windowmove', w, 0, 0, d=.1); x('windowsize', w, 1000, 760, d=.5); foto(pg); prova(pg, w); x('windowclose', w, d=.3)
    q.terminate(); q.wait(5)
esito('mai caduto', None, p.poll()); fine(p, wm)
