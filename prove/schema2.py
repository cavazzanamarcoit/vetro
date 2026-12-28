#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
fine=orologio
"""
from base import *      # ogni combinazione dello schema, premuta davvero, lancia il comando giusto (comandi finti che lasciano una traccia)
H = O + '/h'; B = H + '/.local/bin'; os.makedirs(B); T = O + '/traccia'; K = 'xfce4-keyboard-shortcuts'
def finto(p, n): open(p, 'w').write(f'#!/bin/sh\necho "{n} $*" >>{T}\n'); os.chmod(p, 0o755)
for n in 'vetro-pannello', 'vetro-finestre', 'vetro-cattura': finto(f'{B}/{n}', n)
os.symlink(Q + '/build/vetro-scorciatoie', B + '/vetro-scorciatoie'); os.makedirs(O + '/f')
def xc(p, v, t='string'): S.run(['xfconf-query', '-c', K, '-p', p, '-n', '-t', t, '-s', v])
for g in 'commands', 'xfwm4': xc(f'/{g}/custom/override', 'true', 'bool')
for k, n in ('t', 'terminale'), ('f', 'file'), ('l', 'blocca'): finto(f'{O}/f/{n}', n); xc(f'/commands/custom/<Primary><Alt>{k}', f'{O}/f/{n}')
S.run(['setxkbmap', os.environ.get('TASTIERA', 'it')]); xs = S.Popen(['xfsettingsd', '--disable-wm-check', '--replace'], stderr=S.DEVNULL); dormi(1)
S.run(['bash', Q + '/tasti.sh', 'applica'], env=dict(os.environ, HOME=H, VETRO_PROVA='1'), capture_output=True); dormi(1)
def premi(att, cod, *m):
    open(T, 'w').close()
    for k in m: x('keydown', k, d=.02)
    x('key', cod, d=.05)
    for k in reversed(m): x('keyup', k, d=.02)
    attendi(lambda: open(T).read(), 2); dormi(.1); esito('+'.join(m) + f' {cod}: {att}', att, open(T).read().strip())
CA = 'ctrl', 'alt'; CAM = 'ctrl', 'alt', 'shift'
for c, a in (28, 'terminale'), (41, 'file'), (46, 'blocca'), (33, 'vetro-cattura colore'), (55, 'vetro-pannello --appunti'), (31, 'vetro-pannello --preferenze'), (43, 'vetro-pannello --legenda'), (111, 'vetro-pannello --panoramica'), (19, 'vetro-pannello --ambiente-base'): premi(a, c, *CA)
for i in 1, 2, 3, 4: premi(f'vetro-pannello --ambiente-{i}', 9 + i, *CA); premi(f'vetro-pannello --disposizione-{i}', 9 + i, *CAM)
for c, z in (80, 'sopra'), (81, 'alto-destra'), (87, 'basso-sinistra'), (88, 'sotto'), (89, 'basso-destra'): premi('vetro-finestre ' + z, c, *CA)
premi('vetro-pannello --non-disturbare', 57, *CAM); premi('vetro-finestre sotto', 116, 'alt', 'shift'); premi('vetro-finestre gira-destra', 114, 'alt', 'shift')
fine(xs)
