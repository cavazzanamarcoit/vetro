#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
larghezza_piena=si
inizio=lanciatori | spazi | finestre
centro=menu
fine=musica | vassoio,volume,batteria,controlli | sistema | disposizioni,appunti,legenda,meteo,orologio,notifiche | sessione
"""
from base import *      # il pannello intero: aspetto, ricariche ripetute, consumo da fermo
wm = S.Popen(['xfwm4']); dormi(1); p = pannello(); dormi(2); foto('barra')
def figli(q): return [int(i) for i in S.run(['pgrep', '-P', str(q)], capture_output=True, text=True).stdout.split()]
V = figli(p.pid)[0]      # quello avviato e il guardiano: il pannello vero e suo figlio
def mem(): return next(int(l.split()[1]) for l in open(f'/proc/{V}/smaps_rollup') if l.startswith('Pss:')) // 1024
def cpu(q): v = open(f'/proc/{q}/stat').read().rsplit(')', 1)[1].split(); return (int(v[11]) + int(v[12])) * 10
for a in ('controlli', 'notifiche', 'calendario', 'disposizioni', 'appunti', 'legenda', 'meteo', 'menu', 'panoramica'): az(a, .5); foto(a); x('key', 'Escape', d=.15)
esito('dopo Esc niente resta aperto', ([], []), (fogli(), finestre('^vetro-panoramica$'))); t = open(INI).read(); m0 = mem()
for i in range(12): open(INI, 'w').write(t + f'\n# {i}\n'); dormi(.45)
dormi(1); m1 = mem(); print('MB prima e dopo 12 ricariche:', m0, m1); esito('le ricariche non accumulano memoria', True, m1 - m0 < 12)
pr = [p.pid, V] + figli(V); vivo = [q for q in pr if os.path.exists(f'/proc/{q}')]; c = {q: cpu(q) for q in vivo}; dormi(15); u = sum(cpu(q) - c[q] for q in vivo if os.path.exists(f'/proc/{q}')); print('ms di processore in 15 s da fermo:', u, 'MB:', mem()); esito('da fermo quasi nullo', True, u <= 150); esito('il pannello non è mai caduto', [V], figli(p.pid)); fine(p, wm)
