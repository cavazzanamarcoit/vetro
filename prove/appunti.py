#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pilotato da prove/appunti.sh."""
import gi, os, subprocess as S, sys, time
gi.require_version('Gtk', '3.0'); gi.require_version('GdkPixbuf', '2.0')
from gi.repository import Gtk, Gdk, GLib, GdkPixbuf
if len(sys.argv) > 1:      # un altro programma che copia: tipo, valore, secondi di vita
    c = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD); t, v = sys.argv[1:3]
    w = Gtk.Invisible(); at = Gdk.Atom.intern('CLIPBOARD', False)
    def dai(w, s, info, tempo):
        if info == 0: s.set_text(v, -1)
        else: s.set(s.get_target(), 8, {1: b'secret', 2: v.encode(), 3: ('<b>%s</b>' % v).encode()}[info])
    w.connect('selection-get', dai)
    for n, i in {'testo': [('UTF8_STRING', 0)], 'segreto': [('UTF8_STRING', 0), ('x-kde-passwordManagerHint', 1)], 'file': [('x-special/gnome-copied-files', 2)], 'html': [('UTF8_STRING', 0), ('text/html', 3)]}[t]:
        Gtk.selection_add_target(w, at, Gdk.Atom.intern(n, False), i)
    w.show(); Gtk.selection_owner_set(w, at, 0); GLib.timeout_add(int(float(sys.argv[3]) * 1000), Gtk.main_quit); Gtk.main(); sys.exit()
Q, F = os.environ['Q'], os.environ['F']; male = 0; P = Q + '/build/vetro-pannello'
def dormi(s): f = time.time() + s; [(Gtk.main_iteration_do(False), time.sleep(.005)) for _ in iter(lambda: time.time() < f, False)]
def esito(n, a, b):
    global male; ok = a == b; male += not ok; print(('OK      ' if ok else 'ERRORE  ') + n + ('' if ok else f': atteso {a!r}, trovato {b!r}'), flush=True)
def x(*a): S.run(['xdotool', *a]); dormi(.12)
def foto(n): S.run(['xfce4-screenshooter', '-f', '-s', f'{F}/{n}.png'], stderr=S.DEVNULL)
def apri(): S.run([P, '--appunti']); dormi(.45)
def copia(t, v, vita=.5): p = S.Popen([sys.executable, __file__, t, v, str(vita)]); dormi(.75 if vita < 1 else .6); return p
def aperto(): return bool(S.run(['xdotool', 'search', '--onlyvisible', '--name', '^Vetro$'], capture_output=True).stdout)
wm = S.Popen(['xfwm4']); dormi(1.2); pan = S.Popen([P]); dormi(1.2)
w = Gtk.Window(title='Bersaglio'); tv = Gtk.TextView(); w.add(tv); w.set_default_size(620, 300); w.show_all(); dormi(.3); w.move(20, 20); w.present(); dormi(.4)
b = tv.get_buffer(); cb = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD)
def testo(): return b.get_text(b.get_start_iter(), b.get_end_iter(), False)
def svuota(): b.set_text(''); w.present(); dormi(.15)
def scrivi(q): x('type', '--delay', '15', q); dormi(.15)

copia('testo', 'primo'); dormi(.4); esito('il testo resta dopo la chiusura del programma', 'primo', cb.wait_for_text())
copia('testo', 'secondo con àccènti €'); copia('segreto', 'password123'); copia('testo', 'terzo\n\n  riga due\nriga tre')
apri(); esito('il foglio si apre', True, aperto()); x('key', 'Down'); x('key', 'Return'); dormi(.6)
esito('freccia e Invio incollano la voce', 'secondo con àccènti €', testo()); esito('il foglio si chiude', False, aperto())
svuota(); apri(); scrivi('password'); x('key', 'Return'); dormi(.3); esito('la password marcata non c\'è', '', testo()); x('key', 'Escape'); dormi(.2)
svuota(); apri(); scrivi('ACCENTI'); x('key', 'Return'); dormi(.6); esito('ricerca senza maiuscole né accenti', 'secondo con àccènti €', testo())
svuota(); apri(); scrivi('primo'); x('key', 'ctrl+p'); x('key', 'Escape'); dormi(.2)
for i in range(10): cb.set_text(f'numero {i}', -1); dormi(.13)
apri(); scrivi('primo'); x('key', 'Return'); dormi(.6); esito('la voce fissata sopravvive al limite', 'primo', testo())
svuota(); apri(); scrivi('numero 0'); x('key', 'Return'); dormi(.3); esito('le più vecchie escono', '', testo()); x('key', 'Escape')
svuota(); apri(); x('keydown', 'Return'); dormi(.9); x('keyup', 'Return'); dormi(.6); esito('Invio tenuto premuto non arriva alla finestra', 'numero 9', testo())
copia('html', 'formattato'); dormi(.3); apri(); x('key', 'Return'); dormi(.5); s = cb.wait_for_contents(Gdk.Atom.intern('text/html', False)); esito('conserva il formato', b'<b>formattato</b>', s and s.get_data())
apri(); x('key', 'shift+Return'); dormi(.5); esito('Maiusc+Invio lo toglie', None, cb.wait_for_contents(Gdk.Atom.intern('text/html', False)))
copia('file', 'cut\nfile:///home/a%20b.txt\nfile:///home/c.txt'); dormi(.3); s = cb.wait_for_contents(Gdk.Atom.intern('x-special/gnome-copied-files', False))
esito('file: restano, e "taglia" diventa "copia"', b'copy\nfile:///home/a%20b.txt\nfile:///home/c.txt', s and s.get_data()); s = cb.wait_for_contents(Gdk.Atom.intern('text/uri-list', False)); esito('file: elenco standard', b'file:///home/a%20b.txt\r\nfile:///home/c.txt\r\n', s and s.get_data())
p = GdkPixbuf.Pixbuf.new_from_file_at_scale(Q + '/prove/appunti.png', 900, -1, True) if os.path.exists(Q + '/prove/appunti.png') else Gdk.pixbuf_get_from_window(Gdk.get_default_root_window(), 0, 0, 1280, 800)
cb.set_image(p); dormi(1); cb.set_text('dopo la foto', -1); dormi(.3); apri(); foto('foglio'); x('key', 'Down'); x('key', 'Return'); dormi(.6); i = cb.wait_for_image()
esito('immagine: torna identica', True, bool(i) and i.get_width() == p.get_width() and i.get_pixels()[:3000] == p.get_pixels()[:3000] if i and i.get_n_channels() == p.get_n_channels() else bool(i) and i.get_width() == p.get_width())
svuota(); apri(); scrivi('dopo la'); x('key', 'ctrl+Delete'); x('key', 'Escape'); apri(); scrivi('dopo la'); x('key', 'Return'); dormi(.3); esito('voce tolta', '', testo()); x('key', 'Escape')
# il pannello si ricarica: la cronologia resta
ini = os.environ['XDG_CONFIG_HOME'] + '/vetro/pannello.ini'; t = open(ini).read(); open(ini, 'w').write(t.replace('fine=', 'spessore=40\nfine=')); dormi(1.2)
svuota(); apri(); scrivi('formattato'); x('key', 'Return'); dormi(.6); esito('la ricarica del pannello non la perde', 'formattato', testo())
f = os.environ['XDG_DATA_HOME'] + '/vetro/appunti-fissati.ini'; esito('fissati su disco, leggibili solo dall\'utente', ('primo', 0o600), ('primo' if 'primo' in open(f).read() and 'numero' not in open(f).read() else '?', os.stat(f).st_mode & 0o777) if os.path.exists(f) else None)
S.run([P, '--esci']); dormi(.4); pan.wait(5); pan = S.Popen([P]); dormi(1.2); svuota(); apri(); scrivi('primo'); foto('riavvio'); x('key', 'Return'); dormi(.6); esito('i fissati tornano al riavvio', 'primo', testo())
open(ini, 'w').write(t.replace('ricorda=si', 'ricorda=no')); dormi(1.2); esito('spenta l\'opzione, il file sparisce', False, os.path.exists(f))
esito('il pannello non è mai caduto', None, pan.poll()); pan.terminate(); pan.wait(5); wm.terminate(); wm.wait(5)
print('Tutto riuscito' if not male else f'{male} prove fallite'); sys.exit(male > 0)
