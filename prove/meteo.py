#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=meteo,orologio
"""
from base import *
import datetime as D, http.server, json, threading, urllib.parse as U
log = []; rotto = [0]
class Fin(http.server.BaseHTTPRequestHandler):
    def log_message(s, *a): pass
    def do_GET(s):
        u = U.urlparse(s.path); q = {k: v[0] for k, v in U.parse_qs(u.query).items()}; log.append((u.path, q, s.headers.get('User-Agent')))
        if rotto[0] == 1: s.send_error(500); return
        if 'search' in u.path: r = {'results': [] if 'zzz' in q['name'] else [{'name': 'Città “Prova”', 'latitude': 44.49381, 'longitude': 11.33875, 'admin1': 'Emilia', 'admin2': 'Provincia', 'country': 'Italia'}, {'name': 'Altra', 'latitude': 1, 'longitude': 2, 'country': 'Francia'}]}
        else:
            z = D.datetime.now(D.timezone.utc) + D.timedelta(hours=1); g0 = z.replace(hour=0, minute=0); h = [(g0 + D.timedelta(hours=i)) for i in range(168)]; cod = [0, 2, 3, 45, 61, 71, 95]
            r = {'utc_offset_seconds': 3600, 'current': {'temperature_2m': -0.4, 'apparent_temperature': -3.2, 'relative_humidity_2m': 81, 'wind_speed_10m': 12.4, 'weather_code': 61}, 'hourly': {'time': [t.strftime('%Y-%m-%dT%H:00') for t in h], 'temperature_2m': [i % 24 / 2 for i in range(168)], 'weather_code': [cod[i // 2 % 7] for i in range(168)], 'precipitation_probability': [i % 100 for i in range(168)], 'is_day': [int(7 < t.hour < 18) for t in h]}, 'daily': {'time': [(g0 + D.timedelta(i)).strftime('%Y-%m-%d') for i in range(7)], 'weather_code': cod, 'temperature_2m_max': [9, 8, 12, None, 10, 11, 12], 'temperature_2m_min': [-1, 0, 2, 3, 1, 1, 2], 'precipitation_probability_max': [0, 5, 20, 80, 100, 30, 10]}}
        b = json.dumps(r, ensure_ascii=q.get('name') != 'uni').encode(); b = b[:len(b) // 2] if rotto[0] == 2 else b; s.send_response(200); s.send_header('Content-Length', str(len(b))); s.end_headers(); s.wfile.write(b)
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Fin); threading.Thread(target=srv.serve_forever, daemon=True).start(); os.environ['VETRO_METEO_URL'] = f'http://127.0.0.1:{srv.server_port}'; os.environ['no_proxy'] = '*'
p = pannello(); dormi(2.5); esito('senza luogo nessuna richiesta', [], log); az('meteo', .4); foto('vuoto'); x('type', 'zzz'); x('key', 'Return', d=.7); foto('nessuno'); x('key', 'ctrl+a'); x('type', 'Reggio nell Emilia'); x('key', 'Return', d=.8); foto('esiti'); esito('cerca il nome scritto', ('/v1/search', 'Reggio nell Emilia', 'it'), (log[-1][0], log[-1][1].get('name'), log[-1][1].get('language')))
h = geo(fogli()[0]); clic(h[0] + 90, h[1] + 100, d=1); foto('meteo'); esito('coordinate arrotondate', ('44.49', '11.34'), (log[-1][1].get('latitude'), log[-1][1].get('longitude'))); esito('niente di personale nelle richieste', True, all((a or '').startswith('curl/') for _, _, a in log)); t = open(O + '/c/vetro/meteo.ini').read(); esito('luogo ricordato', True, 'Città “Prova”' in t and '44.49' in t); esito('dati conservati', True, os.path.exists(O + '/k/vetro/meteo.json'))
x('key', 'Escape'); n = len(log); ini('fine=meteo', '[meteo]\ngradi=fahrenheit\n[barra:principale]\nfine=meteo'); dormi(2.3); esito('ricarica: usa i dati conservati', n, len(log)); foto('fahrenheit')
os.utime(O + '/k/vetro/meteo.json', (time.time() - 7200,) * 2); rotto[0] = 1; ini('gradi=fahrenheit', 'gradi=celsius'); dormi(2.6); esito('dati vecchi: riprova', True, len(log) > n); az('meteo', .5); foto('vecchi'); x('key', 'Escape'); rotto[0] = 2; n = len(log); az('meteo', .8); esito('risposta troncata: resta in piedi', None, p.poll()); x('key', 'Escape'); esito('il pannello non è mai caduto', None, p.poll()); fine(p)
