#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu
fine=orologio
[menu]
cerca_file=no
"""
from base import *
cb = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD); p = pannello(); dormi(2.2)
def prova(t, inv=True): cb.set_text('-', -1); az('menu', .25); x('type', '--delay', 4, '--', t, d=.2); x('key', 'Return', d=.25); r = cb.wait_for_text(); x('key', 'Escape', d=.05) if fogli() else 0; return r
for t, r in (('2+2', '4'), ('3,5*2', '7'), ('1.234,5 + 1', '1235,5'), ('15% di 200', '30'), ('80 + 22%', '97,6'), ('2(3+4)', '14'), ('2^10', '1024'), ('-2^2', '-4'), ('sqrt(2)', '1,41421356237'), ('sin 30', '0,5'), ('10/4', '2,5'), ('0,1+0,2', '0,3'), ('5!', '120'), ('7 x 8', '56'), ('(1+2', '3'), ('0x1f', '31'), ('=12*12', '144'), ('100-10%', '90')): esito(t, r, prova(t))
for t in ('2+', '1/0', '12', '7-zip', '((((', '1..2+1', 'e', '9' * 180 + '^9'): az('menu', .25); x('type', '--delay', 1, t, d=.25); esito(f'“{t[:12]}” non copia nulla', '-', (cb.set_text('-', -1), x('key', 'ctrl+a'), x('key', 'BackSpace'), cb.wait_for_text())[-1]); x('key', 'Escape')
esito('emoji in italiano', '🍕', prova(':pizza')); esito('con l’accento o senza', '☕', prova(':caffe')); esito('in inglese', '🦖', prova(':t-rex')); az('menu', .3); x('type', ':'); dormi(.3); foto('emoji'); x('key', 'ctrl+a'); x('type', ':cuore'); dormi(.3); foto('cuore'); x('key', 'ctrl+a'); x('type', '12,5*8 + 10%'); dormi(.3); foto('calcolo'); x('key', 'ctrl+a'); x('type', 'musica'); dormi(.3); foto('musica'); x('key', 'Escape')
esito('il pannello non è mai caduto', None, p.poll()); fine(p)
