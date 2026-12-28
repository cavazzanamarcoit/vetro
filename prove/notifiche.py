#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=orologio,notifiche
[notifiche]
durata=2
"""
from base import *
b = Gio.bus_get_sync(Gio.BusType.SESSION); N = 'org.freedesktop.Notifications'; seg = []
def ch(m, a=None, t=None): return b.call_sync(N, '/org/freedesktop/Notifications', N, m, a, GLib.VariantType(t) if t else None, 0, 4000)
def nota(tit, corpo='', app='Prova', ic='', az=(), h=None, sost=0, ms=-1, d=.25): r = ch('Notify', GLib.Variant('(susssasa{sv}i)', (app, sost, ic, tit, corpo, list(az), h or {}, ms)), '(u)').unpack()[0]; dormi(d); return r
def avvisi(): return sorted(finestre('^vetro-avviso$'), key=lambda w: geo(w)[1])
vecchio = S.Popen(['/usr/lib/x86_64-linux-gnu/xfce4/notifyd/xfce4-notifyd'], stderr=S.DEVNULL); attendi(lambda: b.call_sync('org.freedesktop.DBus', '/', 'org.freedesktop.DBus', 'NameHasOwner', GLib.Variant('(s)', (N,)), None, 0, 2000).unpack()[0])
wm = S.Popen(['xfwm4']); dormi(1); p = pannello()
esito('xfce4-notifyd lascia il posto', True, attendi(lambda: vecchio.poll() is not None)); dormi(.3)
esito('risponde il pannello', 'vetro-pannello', ch('GetServerInformation').unpack()[0])
b.signal_subscribe(None, N, None, None, None, 0, lambda c, s, o, i, n, v, *z: seg.append((n, *v.unpack())))
B = geo(finestre('^vetro-pannello$')[0]); W = 1280
i = nota('Ciao', 'Testo <b>forte</b> &amp; <i>altro</i>', ic='firefox'); a = avvisi(); esito('compare un avviso', 1, len(a)); g = geo(a[0]); esito('in alto a destra', (True, True), (g[0] + g[2] == W - 14, g[1] == 14)); foto('avviso')
esito('se ne va da solo', True, attendi(lambda: not avvisi(), 3)); esito('ma non risulta chiuso', [], seg)
for t in ('<b>rotto', 'a & b < c', '<img src="x"/>foto', '<a href="javascript:x">l</a>', '<script>', '&#0;', '\x01\xff', '<b><i>x</b></i>', 'x' * 5000): nota('Strano', t, d=.05)
dormi(.2); esito('mai più di quattro insieme', 4, len(avvisi())); esito('testi malformati: pannello vivo', None, p.poll())
az('notifiche'); dormi(.2); esito('il foglio si apre e gli avvisi se ne vanno', (1, 0), (len(fogli()), len(avvisi()))); foto('foglio'); f = geo(fogli()[0]); esito('il foglio sta nello schermo', True, f[1] > 0 and f[1] + f[3] <= B[1])
clic(f[0] + f[2] - 40, f[1] + 26); esito('Svuota', 10, len([s for s in seg if s[0] == 'NotificationClosed'])); dormi(.3); f2 = geo(fogli()[0]); esito('il foglio si stringe restando attaccato alla barra', (True, True), (f2[3] < f[3], abs(f2[1] + f2[3] - f[1] - f[3]) <= 1)); foto('vuoto'); x('key', 'Escape')
seg.clear(); i = nota('Azione', 'premi', az=('default', 'Apri', 'si', 'Accetta', 'no', 'Rifiuta')); foto('azioni'); g = geo(avvisi()[0]); clic(g[0] + g[2] * .3, g[1] + g[3] - 25); esito('pulsante di un avviso', [('ActionInvoked', i, 'si'), ('NotificationClosed', i, 2)], seg)
seg.clear(); i = nota('Azione', az=('default', 'Apri')); g = geo(avvisi()[0]); clic(g[0] + 150, g[1] + 25); esito('clic sul corpo', ('ActionInvoked', i, 'default'), seg[0] if seg else None)
i = nota('Uno'); j = nota('Due', sost=i); esito('sostituzione: stesso numero, un solo avviso', (i, 1), (j, len(avvisi()))); seg.clear(); ch('CloseNotification', GLib.Variant('(u)', (i,))); dormi(.2); esito('chiusa dal programma', ([('NotificationClosed', i, 3)], 0), (seg, len(avvisi())))
v = {'x-canonical-private-synchronous': GLib.Variant('s', 'volume'), 'value': GLib.Variant('i', 40)}; nota('Volume', h=v); nota('Volume', h=v); esito('il volume non si accumula', 1, len(avvisi())); foto('volume'); attendi(lambda: not avvisi(), 3)
im = GLib.Variant('(iiibiiay)', (64, 64, 192, False, 8, 3, bytes([200, 60, 90]) * 4096)); nota('Immagine', h={'image-data': im}); nota('Immagine falsa', h={'image-data': GLib.Variant('(iiibiiay)', (9000, 9000, 10, True, 8, 4, b'xx'))}); foto('immagine'); esito('immagini, anche false', None, p.poll()); attendi(lambda: not avvisi(), 3)
g = None; nota('Sosta'); g = geo(avvisi()[0]); x('mousemove', g[0] + 50, g[1] + 20); dormi(2.6); esito('il cursore la trattiene', 1, len(avvisi())); x('mousemove', 300, 400); esito('e poi va via', True, attendi(lambda: not avvisi(), 3))
nota('Urgente', h={'urgency': GLib.Variant('y', 2)}); dormi(2.6); esito('le urgenti restano', 1, len(avvisi())); foto('urgente'); g = geo(avvisi()[0]); clic(g[0] + 60, g[1] + 20, 3); esito('il tasto destro chiude', 0, len(avvisi()))
az('non-disturbare'); nota('Zitta'); esito('Non disturbare: nessun avviso', 0, len(avvisi())); nota('Grave', h={'urgency': GLib.Variant('y', 2)}); esito('tranne le urgenti', 1, len(avvisi())); foto('silenzio')
ini('fine=', 'spessore=40\nfine='); az('notifiche'); foto('ricarica'); esito('la ricarica conserva silenzio e notifiche', True, 'silenzio=1' in open(O + '/d/vetro/stato.ini').read()); f = geo(fogli()[0]); esito('la lista è ancora piena', True, f[3] > 250); x('key', 'Escape'); az('non-disturbare')
w = Gtk.Window(title='Intera'); w.show_all(); w.fullscreen(); dormi(.7); nota('Zitta'); esito('schermo intero: nessun avviso', 0, len(avvisi())); w.destroy(); dormi(.4)
ini('orologio,notifiche', 'orologio'); dormi(3.4); nota('Torna'); esito('tolto il plugin torna quello di XFCE', 'Xfce Notify Daemon', ch('GetServerInformation').unpack()[0])
ini('fine=', 'centro=notifiche\nfine='); esito('rimesso, riprende', True, attendi(lambda: ch('GetServerInformation').unpack()[0] == 'vetro-pannello')); esito('il pannello non è mai caduto', None, p.poll())
fine(p, wm)
