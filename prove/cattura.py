#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=appunti,orologio
"""
from base import *
gi.require_version('GdkPixbuf', '2.0'); from gi.repository import GdkPixbuf
C = Q + '/build/vetro-cattura'; cb = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD); os.environ['HOME'] = O + '/casa'; os.makedirs(O + '/casa/Immagini')
os.makedirs(O + '/c', exist_ok=True); open(O + '/c/user-dirs.dirs', 'w').write('XDG_PICTURES_DIR="$HOME/Immagini"\n')
def pix(p, a, b): i = b * p.get_rowstride() + a * p.get_n_channels(); return tuple(p.get_pixels()[i:i + 3])
def avvia(*a): q = S.Popen([C, *a]); assert attendi(lambda: finestre('^vetro-cattura$'), 5), 'non si apre'; dormi(.25); return q
def imm(): return cb.wait_for_image()
def tira(a, b, c, d): x('mousemove', a, b, d=.05); x('mousedown', 1, d=.05); [x('mousemove', a + (c - a) * i // 6, b + (d - b) * i // 6, d=.02) for i in range(1, 7)]; x('mouseup', 1, d=.35)
wm = S.Popen(['xfwm4']); dormi(1)
w = Gtk.Window(title='Rossa'); a = Gtk.DrawingArea(); w.add(a); a.connect('draw', lambda q, c: (c.set_source_rgb(1, 0, 0), c.paint(), c.set_source_rgb(0, 0, 1), c.rectangle(100, 60, 40, 40), c.fill())); w.set_default_size(400, 300); w.show_all(); w.move(200, 150); dormi(.6)
g = Gdk.Window.get_origin(a.get_window())[1:]; gx, gy = g
q = avvia(); foto('avvio'); tira(gx + 50, gy + 20, gx + 249, gy + 119); p = imm(); esito('area: già copiata al rilascio', (200, 100), (p.get_width(), p.get_height()) if p else None); esito('pixel giusti', ((255, 0, 0), (0, 0, 255)), (pix(p, 5, 5), pix(p, 60, 50))); foto('scelta')
x('key', '3'); tira(gx + 60, gy + 30, gx + 100, gy + 60); x('key', '2'); tira(gx + 110, gy + 100, gx + 200, gy + 40); x('key', '5'); tira(gx + 90, gy + 50, gx + 160, gy + 110); x('key', '1'); x('key', 'c'); tira(gx + 180, gy + 30, gx + 240, gy + 100); x('key', '4'); tira(gx + 60, gy + 110, gx + 240, gy + 110); x('key', '6'); clic(gx + 70, gy + 85); x('type', 'Ciao è'); foto('disegni'); x('key', 'Return'); x('key', 'ctrl+z'); foto('annullato'); x('key', 'Return', d=.8); p = imm()
esito('Invio copia i disegni e chiude', (True, []), (p.get_width() == 200 and pix(p, 10, 25) != (255, 0, 0), finestre('^vetro-cattura$'))); esito('sfocato: il blu non è più puro', True, pix(p, 51, 60) != (0, 0, 255)); esito('senza plugin appunti resta a custodire la copia', None, q.poll()); cb.set_text('altro', -1); dormi(.4); esito('e se ne va quando si copia altro', 0, q.poll())
q = avvia(); clic(gx + 200, gy + 200, d=.4); p = imm(); esito('clic: prende la finestra', (True, True), (395 <= p.get_width() <= 412, 295 <= p.get_height() <= 345) if p else None); print('misura', p and (p.get_width(), p.get_height()), 'finestra', g, S.run(['xdotool','search','--onlyvisible','--name','.'],capture_output=True,text=True).stdout.split()); foto('clic'); x('key', 'ctrl+s', d=.8); f = os.listdir(O + '/casa/Immagini/Schermate'); esito('Ctrl+S salva', 1, len(f)); esito('il file è un PNG', p.get_width(), GdkPixbuf.Pixbuf.new_from_file(O + '/casa/Immagini/Schermate/' + f[0]).get_width()); cb.set_text('altro', -1); dormi(.3)
q = avvia(); x('key', 'Return', d=.4); p = imm(); esito('Invio: tutto lo schermo', (1280, 800), (p.get_width(), p.get_height())); foto('tutto'); x('key', 'Escape', d=.3); cb.set_text('altro', -1); dormi(.3)
q = avvia('finestra'); p = imm(); esito('la finestra in uso', True, 395 <= p.get_width() <= 412); r = S.run([C]); esito('una alla volta', 0, r.returncode); x('key', 'Escape', d=.3); cb.set_text('altro', -1); dormi(.3)
q = avvia(); x('key', 'Escape', d=.3); esito('Esc subito: niente copiato', ('altro', 0), (cb.wait_for_text(), q.poll()))
q = avvia('colore'); x('mousemove', gx + 120, gy + 80); foto('colore'); clic(gx + 120, gy + 80, d=.3); esito('contagocce', '#0000ff', cb.wait_for_text()); cb.set_text('altro', -1); dormi(.3)
q = avvia('colore'); x('mousemove', gx + 139, gy + 80); x('key', 'Right'); x('keydown', 'shift'); x('key', 'Return', d=.3); x('keyup', 'shift'); esito('con le frecce e in rgb()', 'rgb(255, 0, 0)', cb.wait_for_text()); cb.set_text('altro', -1); dormi(.3)
p = pannello(); q = avvia(); tira(gx + 50, gy + 20, gx + 149, gy + 69); x('key', 'Escape', d=2.2); esito('col plugin appunti non resta in memoria', 0, q.poll()); i = imm(); esito('e la copia rimane', (100, 50), (i.get_width(), i.get_height()) if i else None)
m = Gtk.Menu(); [m.append(Gtk.MenuItem(label=f'Voce {i}')) for i in range(4)]; m.show_all(); m.popup_at_widget(a, Gdk.Gravity.CENTER, Gdk.Gravity.CENTER, None); dormi(.4); q = S.Popen([C]); dormi(.8); esito('con un menu aperto si vede lo stesso', 1, len(finestre('^vetro-cattura$'))); foto('menu'); m.popdown(); dormi(.4); x('key', 'Escape', d=.4); esito('e risponde quando il menu si chiude', 0, q.poll()); fine(p, wm)
