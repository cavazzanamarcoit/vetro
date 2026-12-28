#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=finestre
fine=orologio
"""
from base import *
from gi.repository import GdkPixbuf
FI = O + '/c/vetro/finestre.ini'; open(FI, 'w').write('[finestre]\ngap=8\nmargine=8\nevidenzia=sempre\n'); S.run(['xsetroot', '-solid', '#000000'])
wm = S.Popen(['xfwm4', '--compositor=on']); dormi(1.2); p = pannello(); S.run(['xprop', '-root', '-f', '_VETRO_ACCENTO', '32c', '-set', '_VETRO_ACCENTO', str(0xff8000)]); an = S.Popen([Q + '/build/vetro-finestre', 'angoli']); Z = Q + '/build/vetro-finestre'
def apri(n): q = S.Popen(['python3', '-c', f"import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk; w=Gtk.Window(title='{n}',decorated=False); w.set_default_size(300,200); w.show_all(); Gtk.main()"]); attendi(lambda: finestre(f'^{n}$'), 6); dormi(.5); return q, finestre(f'^{n}$')[0]
def imm(n='x'): foto(n); return GdkPixbuf.Pixbuf.new_from_file(f'{F}/{n}.png')
def arancio(im, px, py):
    if not (0 <= px < im.get_width() and 0 <= py < im.get_height()): return None
    q = im.get_pixels()[py * im.get_rowstride() + px * im.get_n_channels():][:3]; return q[0] > 200 and 90 < q[1] < 170 and q[2] < 60
def lati(w, im, f=1): X, Y, L, H = geo(w); return [arancio(im, *q) for q in ((X - f, Y + H // 2), (X + L - 1 + f, Y + H // 2), (X + L // 2, Y - f), (X + L // 2, Y + H - 1 + f))]
def filo(w, im, f=3):
    X, Y, L, H = geo(w); r = []
    for px, py in (X - f, Y + H // 2), (X + L - 1 + f, Y + H // 2), (X + L // 2, Y - f), (X + L // 2, Y + H - 1 + f): q = im.get_pixels()[py * im.get_rowstride() + px * im.get_n_channels():][:3]; r.append(max(q) < 170)
    return r
def su(w): S.run(['xdotool', 'windowactivate', '--sync', w]); dormi(.6)
SI, NO = [True] * 4, [False] * 4
(pa, a), (pb, b) = apri('Uno'), apri('Due'); S.run([Z, 'sinistra', a]); S.run([Z, 'destra', b]); su(a); im = imm('fissa'); esito('contorno sulla attiva', (SI, NO), (lati(a, im), lati(b, im)))
bi = S.Popen(['python3', '-c', "import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk, Gdk; w=Gtk.Window(title='Bianco'); w.set_type_hint(Gdk.WindowTypeHint.DESKTOP); w.set_default_size(1280,800); k=Gtk.CssProvider(); k.load_from_data(b'*{background:#fff}'); w.get_style_context().add_provider(k,900); w.show_all(); Gtk.main()"]); attendi(lambda: finestre('^Bianco$'), 6); dormi(.5); su(a); im = imm('chiaro'); esito('sfondo chiaro: filo scuro fuori, solo sulla attiva', (SI, SI, NO), (lati(a, im), filo(a, im), filo(b, im))); bi.terminate(); dormi(.5)
su(b); im = imm(); esito('segue il fuoco', (NO, SI), (lati(a, im), lati(b, im)))
S.run(['xdotool', 'windowactivate', a]); dormi(.09); im = imm('alone'); im2 = im; S.run([Z, 'alto-sinistra', a]); dormi(.4); im = imm(); esito('segue la misura', SI, lati(a, im)); clic(*[geo(a)[i] - 1 + 0 * i for i in (0, 1)], d=.1)
S.run([Z, 'centro', a]); dormi(.4); esito('centro', SI, lati(a, imm())); X, Y, L, H = geo(a); x('keydown', 'alt'); x('mousemove', X + 100, Y + 80); x('mousedown', 1); [x('mousemove', X + 100 + i * 12, Y + 80 + i * 4, d=.03) for i in range(12)]; im = imm('trascina'); esito('sparisce trascinando', NO, lati(a, im)); x('mouseup', 1); x('keyup', 'alt', d=.6); esito('e torna al rilascio', SI, lati(a, imm()))
S.run([Z, 'sinistra', a]); S.run([Z, 'piena', b]); su(b); x('keydown', 'alt'); az('finestra-dopo', .6); im = imm('alttab'); esito('Alt+Tab: quella che si sta per scegliere, anche se coperta', [True] * 2, [arancio(im, geo(a)[0] - 1, 300), arancio(im, geo(a)[0] + geo(a)[2], 150)]); esito('sotto la barretta', False, arancio(im, geo(a)[0] + geo(a)[2], geo(finestre('^vetro-alt-tab$')[0])[1] + 60)); x('keydown', 'Tab', d=.05); x('keyup', 'Tab', d=.5); im = imm(); esito('Tab: passa alla successiva', SI, lati(b, im)); x('keydown', 'Escape'); x('keyup', 'Escape', d=.1); x('keyup', 'alt', d=.5); esito('Esc: resta sulla attiva', SI, lati(b, imm()))
x('keydown', 'alt'); az('finestra-dopo', .3); x('keyup', 'alt', d=.6); esito('scelta: contorno sulla nuova', SI, lati(a, imm()))
S.run(['wmctrl', '-i', '-r', a, '-b', 'add,maximized_vert,maximized_horz']); dormi(1); im = imm('massima'); esito('massimizzata: nessun filo fisso', False, arancio(im, 1, 400)); S.run(['wmctrl', '-i', '-r', a, '-b', 'remove,maximized_vert,maximized_horz']); dormi(.5); esito('torna', SI, lati(a, imm())); S.run(['wmctrl', '-i', '-r', a, '-b', 'add,fullscreen']); dormi(.6); esito('schermo intero: niente', [], finestre('^vetro-contorno$')); S.run(['wmctrl', '-i', '-r', a, '-b', 'remove,fullscreen']); dormi(.5)
S.run(['wmctrl', '-k', 'on']); dormi(.6); esito('scrivania: niente', [], finestre('^vetro-contorno$')); S.run(['wmctrl', '-k', 'off']); su(a); esito('torna con le finestre', 4, len(finestre('^vetro-contorno$')))
def cpu(): s = open(f'/proc/{an.pid}/stat').read().split(); return (int(s[13]) + int(s[14])) * 10
def risvegli(): return int([l for l in open(f'/proc/{an.pid}/status') if l.startswith('voluntary')][0].split()[1])
dormi(.6); c, r = cpu(), risvegli(); dormi(6); esito('fermo non costa nulla (ms, risvegli)', True, cpu() - c <= 10 and risvegli() - r <= 3); c = cpu(); [su(w) for w in (a, b) * 5]; print('ms di processore per cambio:', (cpu() - c) / 10)
ini2 = lambda t: (open(FI, 'w').write('[finestre]\ngap=8\nmargine=8\n' + t), dormi(.5)); ini2('evidenzia=lampo\n'); S.run([Z, 'sinistra', a]); S.run([Z, 'destra', b]); su(b); S.run(['xdotool', 'windowactivate', '--sync', a]); dormi(.2); n1 = len(finestre('^vetro-contorno$')); dormi(1.2); esito('lampo: compare e svanisce', (4, 0), (n1, len(finestre('^vetro-contorno$'))))
ini2('evidenzia=mai\n'); su(b); esito('mai', [], finestre('^vetro-contorno$')); ini2('evidenzia=sempre\nevidenzia_spessore=5\n'); im = imm('grosso'); esito('spessore 5', (SI, True), (lati(b, im, 5), None not in lati(b, im)))
ini2(''); S.run(['xfconf-query', '-c', 'xfwm4', '-p', '/general/use_compositing', '-n', '-t', 'bool', '-s', 'false']); dormi(1); su(a); im = imm('senza'); esito('senza compositore', (SI, NO), (lati(a, im), lati(b, im))); S.run(['xsetroot', '-solid', '#ffffff']); dormi(.4); im = imm('senza-chiaro'); esito('anche li il filo scuro', (SI, NO), (filo(a, im), filo(b, im))); esito('vivo', None, an.poll()); pa.terminate(); pb.terminate(); dormi(.5); esito('nessuna finestra, nessun contorno', [], finestre('^vetro-contorno$')); fine(p, wm, an)
