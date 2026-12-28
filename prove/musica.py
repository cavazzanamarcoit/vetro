#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=musica | orologio
"""
from base import *
gi.require_version('GdkPixbuf', '2.0'); from gi.repository import GdkPixbuf
px = GdkPixbuf.Pixbuf.new(0, False, 8, 300, 200); px.fill(0xd0503cff); px.savev(O + '/cop.png', 'png', [], [])
XML = '''<node><interface name="org.mpris.MediaPlayer2.Player"><method name="PlayPause"/><method name="Next"/><method name="Previous"/><method name="Seek"><arg type="x" direction="in"/></method><method name="SetPosition"><arg type="o" direction="in"/><arg type="x" direction="in"/></method>
<property name="PlaybackStatus" type="s" access="read"/><property name="Metadata" type="a{sv}" access="read"/><property name="Position" type="x" access="read"/><property name="CanGoNext" type="b" access="read"/><property name="CanGoPrevious" type="b" access="read"/><property name="CanSeek" type="b" access="read"/></interface></node>'''
V = GLib.Variant
class Lett:
    def __init__(s, nome, tit, chi, arte=None):
        s.log = []; s.p = {'PlaybackStatus': V('s', 'Playing'), 'Position': V('x', 65000000), 'CanGoNext': V('b', True), 'CanGoPrevious': V('b', False), 'CanSeek': V('b', True)}; s.meta(tit, chi, arte, False)
        s.c = Gio.DBusConnection.new_for_address_sync(os.environ['DBUS_SESSION_BUS_ADDRESS'], Gio.DBusConnectionFlags(1 | 8), None, None); s.c.register_object('/org/mpris/MediaPlayer2', Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], s.met, lambda c, a, o, i, n: s.p[n], None)
        s.id = Gio.bus_own_name_on_connection(s.c, 'org.mpris.MediaPlayer2.' + nome, 0, None, None)
    def meta(s, tit, chi, arte=None, manda=True):
        m = {'xesam:title': V('s', tit), 'xesam:artist': V('as', [chi]), 'xesam:album': V('s', 'Disco'), 'mpris:length': V('x', 240000000), 'mpris:trackid': V('o', '/brano/1')}
        if arte: m['mpris:artUrl'] = V('s', arte)
        s.p['Metadata'] = V('a{sv}', m); manda and s.manda('Metadata')
    def manda(s, *k): s.c.emit_signal(None, '/org/mpris/MediaPlayer2', 'org.freedesktop.DBus.Properties', 'PropertiesChanged', V('(sa{sv}as)', ('org.mpris.MediaPlayer2.Player', {q: s.p[q] for q in k}, []))); dormi(.25)
    def stato(s, v): s.p['PlaybackStatus'] = V('s', v); s.manda('PlaybackStatus')
    def met(s, c, a, o, i, m, p, inv):
        s.log.append((m, *p.unpack())); inv.return_value(None)
        if m == 'PlayPause': s.stato('Paused' if s.p['PlaybackStatus'].unpack() == 'Playing' else 'Playing')
    def via(s): s.c.close_sync(None); dormi(.3)
wm = S.Popen(['xfwm4']); dormi(1); p = pannello()
def largo(): az('musica', .3); r = bool(fogli()); x('key', 'Escape'); return r
esito('senza musica non si vede', False, largo())
a = Lett('spotify', 'Canzone di prova con un titolo molto lungo che non finisce mai', 'Artista', 'file://' + O + '/cop.png'); dormi(.5); foto('barra'); az('musica'); foto('foglio'); esito('compare quando suona', 1, len(fogli())); g = geo(fogli()[0]); esito('chiede la posizione', True, g[2] > 300)
az('musica-pausa'); esito('pausa', [('PlayPause',)], a.log); foto('pausa'); a.log.clear(); az('musica-avanti'); esito('avanti', [('Next',)], a.log); a.log.clear()
clic(g[0] + g[2] * .6, g[1] + g[3] - 23); esito('spostarsi nel brano', True, bool(a.log) and a.log[-1][0] == 'SetPosition' and 90e6 < a.log[-1][2] < 200e6); x('key', 'Escape'); a.log.clear()
b = Lett('firefox.instance12', 'Video', 'Canale'); dormi(.4); az('musica-pausa'); esito('comanda chi suona', ([], [('PlayPause',)]), (a.log, b.log)); a.stato('Playing'); b.log.clear(); a.log.clear(); az('musica-pausa'); esito('e poi l\'altro', ([('PlayPause',)], []), (a.log, b.log))
az('musica'); foto('due'); x('key', 'Escape'); a.meta('Senza copertina', 'X', 'https://127.0.0.1:1/no.jpg'); a.meta('\x07<b>', '', 'file:///non/esiste'); esito('dati strani: vivo', None, p.poll())
a.via(); b.stato('Stopped'); esito('fermo o chiuso: sparisce', False, largo()); b.via(); ini('fine=', 'spessore=40\nfine='); c = Lett('vlc', 'Dopo', 'Y'); dormi(.4); esito('torna dopo una ricarica', True, largo()); esito('il pannello non è mai caduto', None, p.poll()); fine(p, wm)
