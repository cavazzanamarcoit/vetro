#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu
centro=finestre
fine=spazi,volume,controlli,ambienti | orologio
"""
from base import *
import json
AM = O + '/c/vetro/ambienti.ini'; open(AM, 'w').write('''[Studio]
icona=starred-symbolic
posizione=alto
spazi=6
nascosti=orologio, volume
sfondo=koi
silenzio=si
angoli=no
tasto:<Super>x=commands|@vetro-pannello --menu
tasto:<Alt>F4=commands|@vetro-pannello --panoramica
[Relax]
posizione=non cambiare
spazi=2
profilo=presentazione
nascondi=si
''')
def xc(c, p, v=None, t=None): a = ['xfconf-query', '-c', c, '-p', p] + (['-n', '-t', t, '-s', str(v)] if t else []); r = S.run(a, capture_output=True, text=True); return r.stdout.strip() if not r.returncode else None
K = 'xfce4-keyboard-shortcuts'; TX, TF, TW = '/commands/custom/<Super>x', '/xfwm4/custom/<Alt>F4', '/commands/custom/<Alt>F4'
xc('xfwm4', '/general/workspace_count', 4, 'int'); xc(K, TX, 'vecchio', 'string'); xc(K, TF, 'close_window_key', 'string')
def rad(n): return S.run(['xprop', '-root', n], capture_output=True, text=True).stdout.strip().split('= ')[-1]
def modi():
    import configparser; c = configparser.ConfigParser(delimiters='=', strict=False); c.optionxform = str; c.read(O + '/d/vetro/modi.ini'); return {s: dict(c[s]) for s in c.sections()}
def stato(k):
    if not os.path.exists(O + '/d/vetro/stato.ini'): return '0'
    r = [l.split('=')[1].strip() for l in open(O + '/d/vetro/stato.ini') if l.startswith(k + '=')]; return r[0] if r else '0'
def barra(): g = geo(finestre('^vetro-pannello$')[0]); return 'alto' if g[1] < 100 else 'basso'
def ind(): return finestre('^vetro-indicatore$')
def energia(): return S.run(['powerprofilesctl', 'get'], capture_output=True, text=True).stdout.strip()
E0 = energia(); ini0 = open(INI).read(); wm = S.Popen(['xfwm4']); dormi(1); p = pannello()
base = ('basso', '4', '4', '0, 0', 'vecchio', 'close_window_key', None, '0')
def tutto(): return (barra(), xc('xfwm4', '/general/workspace_count'), rad('_NET_NUMBER_OF_DESKTOPS'), rad('_VETRO_PROFILO'), xc(K, TX), xc(K, TF), xc(K, TW), stato('silenzio'))
esito('di base', base, tutto()); B = os.path.expanduser('~/.local/bin/vetro-pannello')
az('ambiente-1', .9); foto('studio'); esito('indicatore col nome', 1, len(ind())); st = ('alto', '6', '6', '0, 1', B + ' --menu', None, B + ' --panoramica', '1'); esito('Studio', st, tutto()); esito('sfondo voluto', '"koi"', rad('_VETRO_SCENA_VOLUTA')); esito('pannello.ini non toccato', ini0, open(INI).read())
az('ambiente-2', .9); esito('da uno all\'altro, senza passare dalla base', ('2', '3, 1', 'vecchio', 'close_window_key', None, '1'), (tutto()[1], *tutto()[3:])); esito('ricorda ancora i valori di base', ('4', '0', '0'), tuple(modi()['prima'][k] for k in ('spazi', 'silenzio', 'profilo'))); q = S.run(['xset', 'q'], capture_output=True, text=True).stdout; esito('schermo sempre acceso', True, 'timeout:  0' in q)
az('ambiente-base', .9); esito('di nuovo la base', base, tutto()); esito('nulla in sospeso', {}, modi().get('prima', {})); esito('niente sfondo voluto', True, 'not found' in rad('_VETRO_SCENA_VOLUTA'))
az('ambiente-dopo', .8); esito('ciclo: il primo', 'alto', barra()); p.terminate(); p.wait(5); p = pannello(); esito('riavvio: ambiente ancora attivo', st, tutto()); t = open(AM).read(); open(AM, 'w').write(t.replace('spazi=6', 'spazi=5').replace('posizione=alto', 'posizione=basso')); dormi(1); esito('modificato mentre e attivo', ('basso', '5'), tutto()[:2])
open(AM, 'w').write(t.split('[Relax]')[1].join(['[Relax]', ''])); dormi(1); esito('eliminato mentre e attivo: torna la base', base, tutto()); open(AM, 'w').write(t); dormi(.6)
az('profilo-gioco', .6); esito('gioco', ('2, 1', '1'), (rad('_VETRO_PROFILO'), stato('silenzio'))); az('profilo-gioco', .6); esito('lo stesso comando lo toglie', ('0, 0', '0'), (rad('_VETRO_PROFILO'), stato('silenzio')))
az('profilo-batteria', .6); esito('batteria: risparmio e niente silenzio', ('1, 0', '0', 'power-saver' if S.run(['pkcheck', '--action-id', 'org.freedesktop.UPower.PowerProfiles.switch-profile', '--process', str(os.getpid())], capture_output=True).returncode == 0 else E0), (rad('_VETRO_PROFILO'), stato('silenzio'), energia())); az('profilo-normale', .6); esito('energia come prima', E0, energia()); q = S.run(['xset', 'q'], capture_output=True, text=True).stdout; esito('salvaschermo come prima', False, 'timeout:  0' in q)
az('profilo-presentazione', .5); p.terminate(); p.wait(5); S.run(['xprop', '-root', '-remove', '_VETRO_PROFILO']); p = pannello(); esito('sessione nuova: presentazione finita', ('0, 0', '0', {}), (rad('_VETRO_PROFILO'), stato('silenzio'), modi().get('prima', {})))
az('ambienti', .5); foto('foglio'); f = geo(fogli()[0]); clic(f[0] + 100, f[1] + 92, d=.9); esito('clic sul foglio', 'alto', barra()); foto('attivo'); az('ambiente-base', .8); az('volume-su', .3); foto('volume'); g = geo(ind()[0]); esito('indicatore al centro', True, abs(g[0] + g[2] / 2 - 640) < 3); dormi(2); esito('sparisce da solo', [], ind())
a = S.run(['ps', '-o', 'cputime=', '-p', str(p.pid)], capture_output=True, text=True).stdout.strip(); esito('mai caduto', None, p.poll()); esito('energia', E0, energia()); fine(p, wm)
