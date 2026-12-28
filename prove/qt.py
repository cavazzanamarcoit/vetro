#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=orologio
[aspetto]
accento=scelto
colore_accento=#a99fe6
"""
from base import *
os.environ['QT_QPA_PLATFORMTHEME'] = 'qt5ct'; wm = S.Popen(['xfwm4']); dormi(1); p = pannello()
for n in ('qt5ct', 'qt6ct'):
    f = f'{O}/c/{n}/{n}.conf'; esito(n + ': schema scritto', True, os.path.exists(f) and 'colors/Vetro.conf' in open(f).read()); q = S.Popen([n], stderr=S.DEVNULL); attendi(lambda: finestre('Configuration Tool'), 8); dormi(1); foto(n); q.terminate(); q.wait(5); dormi(.3)
ini('accento=scelto', 'accento=scelto\ntema=chiaro'); q = S.Popen(['qt6ct'], stderr=S.DEVNULL); attendi(lambda: finestre('Configuration Tool'), 8); dormi(1); foto('chiaro'); q.terminate(); fine(p, wm)
