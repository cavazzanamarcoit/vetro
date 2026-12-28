#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu,lanciatori | spazi | finestre
fine=volume,controlli | ambienti,orologio,notifiche | sessione
[aspetto]
accento=sfondo
"""
from base import *
os.environ.pop('GTK_THEME', None); X = lambda *a: S.run(['xfconf-query', *a], capture_output=True, text=True).stdout.strip(); X('-c', 'xsettings', '-p', '/Net/ThemeName', '-n', '-t', 'string', '-s', 'Vetro'); X('-c', 'xsettings', '-p', '/Net/IconThemeName', '-n', '-t', 'string', '-s', 'Vetro')
def tema(): return X('-c', 'xsettings', '-p', '/Net/ThemeName')
def tinta(v): S.run(['xprop', '-root', '-f', '_VETRO_TINTA', '32c', '-set', '_VETRO_TINTA', str(v)]); dormi(.6)
def css(): return open(f'{O}/d/themes/{tema()}/gtk-3.0/gtk.css').read()
def acc(): return css().split('v_accento ')[1][:7]
xs = S.Popen(['xfsettingsd', '--disable-wm-check', '--replace'], stderr=S.DEVNULL); wm = S.Popen(['xfwm4']); dormi(1); tinta(0x7a3fb0); p = pannello(); esito('tema gemello attivo', True, tema() in ('Vetro-A', 'Vetro-B')); a = acc(); r, g, b = (int(a[i:i + 2], 16) for i in (1, 3, 5)); esito('accento viola e chiaro', True, b > g and r > g and b > 200)
W = S.Popen(['python3', '-c', '''import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk
w=Gtk.Window(title='campione'); b=Gtk.Box(orientation=1,spacing=10,margin=20); w.add(b); s=Gtk.Switch(active=True,halign=1); b.add(s); c=Gtk.CheckButton(label='Spunta',active=True); b.add(c); q=Gtk.Button(label='Conferma'); q.get_style_context().add_class('suggested-action'); b.add(q); b.add(Gtk.Button(label='Normale')); k=Gtk.Scale.new_with_range(0,0,100,1); k.set_value(60); b.add(k); b.add(Gtk.Entry(text='Testo')); l=Gtk.ListBox(); [l.add(Gtk.Label(label='Riga %d'%i,margin=6)) for i in range(3)]; l.select_row(l.get_row_at_index(1)); b.add(l); w.set_default_size(330,420); w.show_all(); w.move(20,20); Gtk.main()''']); attendi(lambda: finestre('^campione$'), 5); dormi(.6); az('controlli', .6); foto('scuro'); x('key', 'Escape')
t1 = tema(); tinta(0x1f8a5a); esito('cambia sfondo: cambia nome e colore', (True, True), (tema() != t1, acc() != a)); az('ambienti', .5); foto('verde'); x('key', 'Escape'); t2 = tema(); tinta(0x1f8a5a); esito('stesso colore: niente da rifare', t2, tema())
ini('accento=sfondo', 'accento=sfondo\ntema=chiaro'); esito('versione chiara', True, 'gtk-contained.css' in css()); a4 = open(O + '/c/gtk-4.0/gtk.css').read(); esito('GNOME: chiaro', (True, "'prefer-light'"), ('window_bg_color #f3f2f5' in a4, S.run(['gsettings', 'get', 'org.gnome.desktop.interface', 'color-scheme'], capture_output=True, text=True).stdout.strip())); az('controlli', .6); foto('chiaro'); x('key', 'Escape'); az('menu', .7); foto('menu-chiaro'); x('key', 'Escape'); az('notifiche', .5); foto('notifiche-chiaro'); x('key', 'Escape')
z = S.Popen(['gnome-font-viewer'], stderr=S.DEVNULL, stdout=S.DEVNULL); attendi(lambda: x('search', '--onlyvisible', '--class', 'font-viewer', d=0), 8); dormi(1.5); foto('gnome-chiaro'); z.terminate(); ini('tema=chiaro', 'tema=scuro'); z = S.Popen(['gnome-font-viewer'], stderr=S.DEVNULL, stdout=S.DEVNULL); attendi(lambda: x('search', '--onlyvisible', '--class', 'font-viewer', d=0), 8); dormi(1.5); foto('gnome-scuro'); z.terminate()
import datetime; h = datetime.datetime.now(); f = lambda m: (h + datetime.timedelta(minutes=m)).strftime('%H:%M'); ini('tema=scuro', f'tema=automatico\nchiaro_da={f(-60)}\nchiaro_a={f(60)}'); esito('automatico: di giorno', True, 'gtk-contained.css' in css()); ini(f'chiaro_da={f(-60)}', f'chiaro_da={f(30)}'); esito('automatico: di sera', True, 'contained-dark' in css())
ini('accento=sfondo', 'accento=neutro'); esito('neutro e scuro: il tema di base', 'Vetro', tema()); X('-c', 'xsettings', '-p', '/Net/ThemeName', '-s', 'Adwaita'); ini('accento=neutro', 'accento=scelto\ncolore_accento=#ff8800'); esito('tema scelto dall\'utente: non lo tocca', 'Adwaita', tema()); esito('mai caduto', None, p.poll()); W.terminate(); fine(p, wm, xs)
