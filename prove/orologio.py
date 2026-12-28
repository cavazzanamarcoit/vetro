#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=notifiche,orologio
[orologio]
suono=no
"""
from base import *
import datetime as D
os.environ['HOME'] = O + '/casa'; C = O + '/d/evolution/calendar/system'; os.makedirs(C); B = O + '/casa/bin'; os.makedirs(B); os.environ['PATH'] = B + ':' + os.environ['PATH']; open(B + '/gnome-calendar', 'w').write(f'#!/bin/sh\necho "$@" >>{O}/cal\n'); os.chmod(B + '/gnome-calendar', 0o755)
o = D.date.today(); g = o.strftime('%Y%m%d'); dm = (o + D.timedelta(1)).strftime('%Y%m%d'); pr = o.replace(day=1); alt = pr if o.day > 1 else o.replace(day=2)
def ev(u, *r): return '\r\n'.join(['BEGIN:VEVENT', 'UID:' + u, 'DTSTAMP:20250101T000000Z', *r, 'END:VEVENT', ''])
open(C + '/calendar.ics', 'w', newline='').write('BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//x//x//IT\r\n' + ev('a', f'DTSTART:{g}T083000Z', f'DTEND:{g}T093000Z', 'SUMMARY:Riunione è lunga', 'LOCATION:Sala 2') + ev('b', f'DTSTART;VALUE=DATE:{g}', f'DTEND;VALUE=DATE:{dm}', 'SUMMARY:Compleanno') + ev('c', f'DTSTART:{pr:%Y%m%d}T180000', f'DTEND:{pr:%Y%m%d}T190000', 'RRULE:FREQ=DAILY;COUNT=60', 'SUMMARY:Palestra') + 'END:VCALENDAR\r\n')
off = int(D.datetime.now().astimezone().utcoffset().total_seconds()); m0 = int(D.datetime.combine(o, D.time()).timestamp())
t = time.time(); r = S.run([Q + '/build/vetro-eventi', str(m0), str(m0 + 86400)], capture_output=True, text=True); print('ms lettura eventi:', int((time.time() - t) * 1000), r.stderr[:300]); v = sorted((l.split('\t') for l in r.stdout.splitlines()), key=lambda c: c[4]); esito('eventi del giorno, con ripetizioni e fusi', [('Compleanno', m0, m0 + 86400, '1'), ('Palestra', m0 + 18 * 3600, m0 + 19 * 3600, '0'), ('Riunione è lunga', m0 + 8 * 3600 + 1800 + off, m0 + 9 * 3600 + 1800 + off, '0')], [(c[4], int(c[0]), int(c[1]), c[2]) for c in v])
p = pannello(); az('calendario', .2); foto('subito'); attendi(lambda: geo(fogli()[0])[3] > 380, 5); dormi(.4); foto('eventi'); h = geo(fogli()[0]); print('foglio', h); esito('foglio aperto', 1, len(fogli()))
stato = lambda: int(next((l.split('=')[1] for l in open(O + '/d/vetro/stato.ini') if l.startswith('timer')), 0)) if os.path.exists(O + '/d/vetro/stato.ini') else 0
clic(h[0] + 70, h[1] + h[3] - 30, d=.4); esito('timer da 5 minuti', True, 295 <= stato() - time.time() <= 301); foto('timer'); clic(h[0] + h[2] - 110, h[1] + h[3] - 30, d=.3); esito('un minuto in più', True, 354 <= stato() - time.time() <= 361); ini('suono=no', 'suono=si\nsuono=no'); esito('resta dopo una ricarica', True, stato() > 0); foto('ricarica'); az('calendario', .8); h = geo(fogli()[0]); clic(h[0] + h[2] - 40, h[1] + h[3] - 30, d=.3); esito('si ferma', 0, stato())
def campo(t): h = geo(fogli()[0]); clic(h[0] + h[2] - 45, h[1] + h[3] - 30, d=.15); x('key', 'ctrl+a'); x('type', t); x('key', 'Return', d=.3); s = stato(); vetro = s and round(s - time.time()); s and (clic(h[0] + h[2] - 40, h[1] + h[3] - 30, d=.25)); return vetro
for t, s in (('1:30', 90), ('1h 20m', 4800), ('2,5', 150), ('boh', 0)): c = campo(t); esito(f'“{t}”', True, abs(c - s) <= 1)
foto('errore'); campo_ = geo(fogli()[0]); clic(campo_[0] + campo_[2] - 45, campo_[1] + campo_[3] - 30); x('key', 'ctrl+a'); x('type', '2s'); x('key', 'Return', d=.2); x('key', 'Escape'); esito('allo scadere avvisa', True, attendi(lambda: finestre('^vetro-avviso$'), 4)); foto('scaduto'); esito('e si azzera', 0, stato())
az('calendario', .8); h = geo(fogli()[0]); foto('riga'); clic(h[0] + 90, h[1] + h[3] - 80, d=.5); esito('clic su un evento apre il calendario', f'--date={o}', open(O + '/cal').read().strip() if os.path.exists(O + '/cal') else None); esito('il pannello non è mai caduto', None, p.poll()); fine(p)
