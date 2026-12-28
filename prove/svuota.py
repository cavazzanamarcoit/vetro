#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Svuota la finestra dello sfondo, come fa X al ritorno dal blocco schermo, e controlla che torni intera.
Uso: prove/svuota.py PROGRAMMA NUMERO_SCHERMO SCENA...   (in uno Xephyr, non tocca la sessione)"""
import ctypes as C, os, subprocess as S, sys, tempfile, time
prog, num, scene = sys.argv[1], sys.argv[2], sys.argv[3:]
X = C.CDLL('libX11.so.6'); P, U, I = C.c_void_p, C.c_ulong, C.c_int
X.XOpenDisplay.restype = P; X.XDefaultRootWindow.restype = U; X.XDefaultRootWindow.argtypes = [P]
X.XGetImage.restype = P; X.XGetImage.argtypes = [P, U, I, I, C.c_uint, C.c_uint, U, I]; X.XDestroyImage = None
X.XInternAtom.restype = U; X.XInternAtom.argtypes = [P, C.c_char_p, I]; X.XGetSelectionOwner.restype = U; X.XGetSelectionOwner.argtypes = [P, U]
X.XClearArea.argtypes = [P, U, I, I, C.c_uint, C.c_uint, I]; X.XSync.argtypes = [P, I]; X.XFree.argtypes = [P]
L, A = 1280, 720
xe = S.Popen(['Xephyr', ':' + num, '-screen', f'{L}x{A}', '-ac'], stdout=S.DEVNULL, stderr=S.DEVNULL); time.sleep(1.2)
os.environ['DISPLAY'] = ':' + num; d = X.XOpenDisplay(None); r = X.XDefaultRootWindow(d); vuoti = 0
class Img(C.Structure): _fields_ = [('w', I), ('h', I), ('xo', I), ('f', I), ('data', P)]
def buchi():      # riquadri 32x32 tutti del colore di fondo della finestra
    p = X.XGetImage(d, r, 0, 0, L, A, 0xffffffff, 2); im = C.cast(p, C.POINTER(Img)).contents; b = C.string_at(im.data, L * A * 4); X.XFree(im.data); X.XFree(p)
    riga = b'\xfe\x00\xff'; n = 0
    for y in range(0, A - 31, 32):
        for x in range(0, L, 32):
            n += all(b[((y + k) * L + x + q) * 4:][:3] == riga for k, q in ((1, 1), (9, 20), (16, 16), (25, 6), (30, 30)))
    return n
with tempfile.TemporaryDirectory() as t:
    os.makedirs(t + '/vetro'); amb = dict(os.environ, XDG_CONFIG_HOME=t); amb.pop('XDG_GREETER_DATA_DIR', None)
    for s in scene:
        for ferma in ('no', 'si'):
            open(t + '/vetro/sfondo.ini', 'w').write(f'[sfondo]\nstile={s}\nferma={ferma}\nfps=60\nfondo=#ff00fe\nalterna=0\n')
            p = S.Popen([prog], env=amb, stderr=S.DEVNULL); time.sleep(.7); prima = buchi()
            w = X.XGetSelectionOwner(d, X.XInternAtom(d, b'_VETRO_SFONDO_S0', 0)); X.XClearArea(d, w, 0, 0, 0, 0, 1); X.XSync(d, 0); time.sleep(.35)
            dopo = buchi(); p.terminate(); p.wait()
            if not w or dopo > prima: vuoti += 1; print(f'  {s} (ferma={ferma}): {dopo - prima} riquadri vuoti')
print(f'{len(scene)} scene, {vuoti} casi con buchi'); xe.terminate(); xe.wait(); sys.exit(vuoti > 0)
