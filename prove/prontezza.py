#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Misura quanto passa fra un clic (o il passaggio del cursore) e la risposta sullo schermo, in uno Xephyr isolato.
Uso: prove/prontezza.py PANNELLO CARTELLA_PLUGIN CARTELLA_TEMI SCHERMO [ritardo]
Per ogni gesto: primo cambiamento / immagine ferma, in ms (mediana di 5)."""
import ctypes as C, os, shutil, statistics, subprocess as S, sys, tempfile, time
if len(sys.argv) == 2:      # la finestra di prova: pulsanti e un menu con sottomenu
    import gi; gi.require_version('Gtk', '3.0'); from gi.repository import Gtk
    w = Gtk.Window(title='Prova'); b = Gtk.Box(orientation=1); w.add(b); m = Gtk.MenuBar(); b.add(m); a = Gtk.MenuItem(label='Aaaaaaaa'); m.add(a); s = Gtk.Menu(); a.set_submenu(s)
    for i in range(3):
        k = Gtk.MenuItem(label=f'Voce numero {i}'); s.add(k); q = Gtk.Menu(); [q.add(Gtk.MenuItem(label=f'Sotto {i} {j}')) for j in range(3)]; k.set_submenu(q)
    b.pack_end(Gtk.Button(label='Pulsante'), True, True, 0); w.set_default_size(300, 200); w.connect('destroy', Gtk.main_quit); w.show_all(); w.move(20, 20); Gtk.main(); sys.exit()
pan, plug, temi, num = sys.argv[1:5]; rit = sys.argv[5] if len(sys.argv) > 5 else None
if 'DBUS_FINTO' not in os.environ: os.environ['DBUS_FINTO'] = '1'; os.execvp('dbus-run-session', ['dbus-run-session', '--', sys.executable, *sys.argv])
X = C.CDLL('libX11.so.6'); T = C.CDLL('libXtst.so.6'); P, U, I, N = C.c_void_p, C.c_ulong, C.c_int, C.c_uint
X.XOpenDisplay.restype = P; X.XDefaultRootWindow.restype = U; X.XDefaultRootWindow.argtypes = [P]; X.XGetImage.restype = P; X.XGetImage.argtypes = [P, U, I, I, N, N, U, I]; X.XFree.argtypes = [P]; X.XSync.argtypes = [P, I]
T.XTestFakeMotionEvent.argtypes = [P, I, I, I, U]; T.XTestFakeButtonEvent.argtypes = [P, N, I, U]
class Img(C.Structure): _fields_ = [('w', I), ('h', I), ('xo', I), ('f', I), ('data', P)]
xe = S.Popen(['Xephyr', ':' + num, '-screen', '1280x800', '-ac'], stdout=S.DEVNULL, stderr=S.DEVNULL); time.sleep(1); os.environ['DISPLAY'] = ':' + num; d = X.XOpenDisplay(None); r = X.XDefaultRootWindow(d)
def img(x, y, w, h):
    p = X.XGetImage(d, r, x, y, w, h, 0xffffffff, 2); i = C.cast(p, C.POINTER(Img)).contents; b = C.string_at(i.data, w * h * 4); X.XFree(i.data); X.XFree(p); return b
def vai(x, y): T.XTestFakeMotionEvent(d, -1, x, y, 0); X.XSync(d, 0)
def clic(): T.XTestFakeButtonEvent(d, 1, 1, 0); T.XTestFakeButtonEvent(d, 1, 0, 0); X.XSync(d, 0)
def misura(gesto, zona, prima=None, per=.4):
    a, z = [], []
    for _ in range(5):
        if prima: prima(); time.sleep(.3)
        v = img(*zona); t = time.perf_counter(); p = u = None; gesto()
        while (o := time.perf_counter() - t) < per:
            n = img(*zona)
            if n != v: u = o * 1000; p = p or u; v = n
            time.sleep(.001)
        a.append(p or 999); z.append(u or 999)
    return f'{statistics.median(a):4.0f} / {statistics.median(z):4.0f}'
D = tempfile.mkdtemp(); os.makedirs(D + '/vetro'); asp = f'[aspetto]\nritardo={rit}\n' if rit else ''
open(D + '/vetro/pannello.ini', 'w').write('[barra:principale]\nposizione=basso\nspessore=38\nmargine=8\ncentro=menu\nfine=orologio\n' + asp)
if os.path.isdir(temi): os.makedirs(D + '/d'); shutil.copytree(temi, D + '/d/themes')
amb = dict(os.environ, XDG_CONFIG_HOME=D, XDG_DATA_HOME=D + '/d', VETRO_PLUGIN=plug, GTK_THEME='Vetro', NO_AT_BRIDGE='1'); q = dict(env=amb, stdout=S.DEVNULL, stderr=S.DEVNULL)
ps = [S.Popen(['xfwm4'], **q)]; time.sleep(1); ps.append(S.Popen([pan], **q)); time.sleep(3)
ps.append(S.Popen([sys.executable, __file__, 'finestra'], **q)); time.sleep(1.3)
fuori = lambda: vai(700, 100); M = (640, 773); FO = (340, 230, 600, 510)
def aperto():
    vai(*M); v = img(*FO); time.sleep(.05); clic(); time.sleep(.5)
def chiudi():
    if img(400, 400, 8, 8) != sfondo: vai(*M); clic()
sfondo = img(400, 400, 8, 8)
print('apertura del menu        ', misura(clic, FO, lambda: (chiudi(), time.sleep(.3), vai(*M))), flush=True)
if img(400, 400, 8, 8) == sfondo: vai(*M); clic(); time.sleep(.5)
print('cursore su un programma  ', misura(lambda: vai(700, 420), (560, 380, 340, 80), lambda: vai(700, 740 - 60)))
print('cursore su una categoria ', misura(lambda: vai(420, 420), (355, 380, 150, 80), lambda: vai(700, 740 - 60)))
k = [0]
def cat(): k[0] ^= 1; vai(420, 330 if k[0] else 400)
print('clic su una categoria    ', misura(clic, (540, 260, 380, 440), cat))
chiudi(); time.sleep(.4)
O = (1000, 480, 270, 270); ov = img(*O)
print('apertura dell\'orologio   ', misura(clic, O, lambda: (vai(1240, 773), img(*O) != ov and clic())))
if img(*O) != ov: clic()
print('cursore su un pulsante   ', misura(lambda: vai(170, 170), (100, 150, 60, 40), fuori))
print('menu di un programma     ', misura(clic, (24, 50, 100, 60), lambda: (S.run(['xdotool', 'key', 'Escape', 'Escape']), vai(60, 35))))
S.run(['xdotool', 'key', 'Escape', 'Escape']); vai(60, 35); time.sleep(.2); clic(); time.sleep(.4)
print('sottomenu                ', misura(lambda: (vai(80, 97), vai(81, 98), vai(82, 98)), (212, 80, 60, 90), lambda: (S.run(['xdotool', 'key', 'Escape', 'Escape', 'Escape']), vai(60, 35), clic())))
if os.environ.get('FOTO'): vai(60, 35); time.sleep(.3); vai(80, 97); vai(82, 98); time.sleep(.5); S.run(['xfce4-screenshooter', '-f', '-s', os.environ['FOTO']], env=amb)
for p in reversed(ps): p.terminate(); p.wait()
xe.terminate(); xe.wait(); shutil.rmtree(D)
