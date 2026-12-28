#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu,lanciatori | spazi | finestre
centro=musica
fine=vassoio,volume,batteria,controlli,ambienti | sistema | disposizioni,appunti,legenda,meteo,orologio,notifiche | script,separatore
[script]
comando=date
ogni=1
"""
# Sotto sforzo. STRESS sceglie le parti: tocchi finestre raffiche file scene finestrelle (tutte se manca); SEME ripete la stessa sequenza.
# Programmi, audio, rete e spegnimento sono finti: nulla esce dallo schermo di prova.
from base import *
import ctypes as C, random
SEME = int(os.environ.get('SEME', '0')) or int(time.time()); R = random.Random(SEME); parti = os.environ.get('STRESS', 'tocchi finestre raffiche file scene finestrelle').split(); DUR = float(os.environ.get('DURATA', '30')); print('seme', SEME)
os.makedirs(O + '/finti', exist_ok=True)
for n in 'xfce4-session-logout xflock4 systemctl loginctl pactl nmcli nm-connection-editor xdg-open exo-open thunar xfce4-terminal xfce4-taskmanager xfce4-appfinder xfce4-display-settings xfce4-screenshooter gnome-calendar pavucontrol blueman-manager xfce4-power-manager-settings xfce4-keyboard-settings pkill curl flatpak gtk-launch paplay canberra-gtk-play xkill'.split():
    open(f'{O}/finti/{n}', 'w').write('#!/bin/sh\nexit 0\n'); os.chmod(f'{O}/finti/{n}', 0o755)
os.makedirs(O + '/share/applications', exist_ok=True)
for n in os.listdir('/usr/share'):
    if n != 'applications': os.symlink('/usr/share/' + n, O + '/share/' + n)
for i in range(300): open(f'{O}/share/applications/p{i}.desktop', 'w').write(f'[Desktop Entry]\nType=Application\nName=Programma {i} àè\nExec=true %U\nIcon=firefox\nCategories={R.choice(["Office", "Game", "Network", "System", "Nulla", ""])};\n')
amb = dict(os.environ, PATH=O + '/finti:' + os.environ['PATH'], XDG_DATA_DIRS=O + '/share', HOME=O + '/casa', DBUS_SYSTEM_BUS_ADDRESS='unix:path=/nulla', PULSE_SERVER='nulla'); LOG = O + '/pannello.log'
B = Q + '/build/'; er = open(LOG, 'w'); pr = {}
def parti_prog(n, *a): pr[n] = S.Popen([B + n, *a], env=amb, stdout=er, stderr=er)
wm = S.Popen(['xfwm4']); dormi(1); parti_prog('vetro-sfondo'); parti_prog('vetro-finestre', 'angoli'); parti_prog('vetro-pannello'); assert attendi(lambda: finestre('^vetro-pannello$'), 8); dormi(2)
def cadute(): er.flush(); return [l.strip() for l in open(LOG, errors='replace') if 'caduto' in l or 'crashed' in l or 'AddressSanitizer' in l or 'runtime error' in l]
def figlio(): r = S.run(['pgrep', '-P', str(pr['vetro-pannello'].pid)], capture_output=True, text=True).stdout.split(); return r[0] if r else None
def pss(q): 
    try: return next(int(l.split()[1]) for l in open(f'/proc/{q}/smaps_rollup') if l.startswith('Pss:')) // 1024
    except (OSError, TypeError): return -1
def cpu(q): v = open(f'/proc/{q}/stat').read().rsplit(')', 1)[1].split(); return (int(v[11]) + int(v[12])) * 10
X = C.CDLL('libX11.so.6'); T = C.CDLL('libXtst.so.6'); X.XOpenDisplay.restype = C.c_void_p; X.XSync.argtypes = [C.c_void_p, C.c_int]; X.XKeysymToKeycode.argtypes = [C.c_void_p, C.c_ulong]
T.XTestFakeMotionEvent.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_ulong]; T.XTestFakeButtonEvent.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]; T.XTestFakeKeyEvent.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]; d = X.XOpenDisplay(None)
def muovi(a, b): T.XTestFakeMotionEvent(d, -1, a, b, 0); X.XSync(d, 0)
def preme(b): T.XTestFakeButtonEvent(d, b, 1, 0); T.XTestFakeButtonEvent(d, b, 0, 0); X.XSync(d, 0)
def tasto(*k):
    c = [X.XKeysymToKeycode(d, v) for v in k]; [T.XTestFakeKeyEvent(d, v, 1, 0) for v in c]; [T.XTestFakeKeyEvent(d, v, 0, 0) for v in reversed(c)]; X.XSync(d, 0)
AZ = 'menu legenda appunti notifiche non-disturbare controlli luce-notturna musica-pausa panoramica disposizioni finestra-dopo finestra-prima ambienti calendario meteo ambiente-dopo profilo-gioco profilo-normale volume-su'.split()
BUS = Gio.bus_get_sync(Gio.BusType.SESSION)      # tenuto: se sparisce, i messaggi non partono
def dbus(a): BUS.call('org.vetro.Pannello', '/org/vetro/Pannello', 'org.vetro.Pannello', 'Azione', GLib.Variant('(s)', (a,)), None, 0, 2000, None, None)
def fine_parte(n, prima):
    [tasto(0xff1b) for _ in range(3)]; muovi(640, 300); dormi(2.5); f = figlio(); vivi = [(k, v.poll()) for k, v in pr.items() if v.poll() is not None]; c = cadute()
    esito(f'{n}: nessuno è caduto', ([], []), (vivi, c[:3])); print(f'  {n}: MB {prima} → {pss(f)}; sfondo {pss(pr["vetro-sfondo"].pid)}, finestre {pss(pr["vetro-finestre"].pid)}')
    dbus('menu'); ok = attendi(fogli, 4); esito(f'{n}: risponde ancora', True, ok); foto(n); ok or print('  registro:', *open(LOG, errors='replace').read().splitlines()[-6:], sep='\n    '); tasto(0xff1b); dormi(.4)
    a = {k: cpu(q) for k, q in (('pannello', f), ('finestre', pr['vetro-finestre'].pid))}; dormi(4); print('  ms in 4 s da fermo:', {k: cpu(q) - a[k] for k, q in (('pannello', f), ('finestre', pr['vetro-finestre'].pid))})

if 'tocchi' in parti:
    m = pss(figlio()); t = time.time(); n = 0
    while time.time() - t < DUR:
        r = R.random(); n += 1
        if r < .4: muovi(R.randrange(1280), R.choice([R.randrange(755, 800), R.randrange(800)])); preme(R.choice([1, 1, 1, 3, 4, 5, 2]))
        elif r < .6: muovi(R.randrange(1280), R.randrange(800))
        elif r < .75: tasto(R.choice([0xff1b, 0xff0d, 0xff09, 0xff51, 0xff52, 0xff53, 0xff54, 0xffff, 0xff08, 0x20]))
        elif r < .87: tasto(ord(R.choice('abcdefgimnoprstu0123456789:')))
        else: dbus(R.choice(AZ))
        dormi(R.choice([0, .005, .02, .08]))
    print('  gesti:', n); fine_parte('tocchi', m)
if 'finestre' in parti:
    m = pss(figlio()); t = time.time(); ap = []; n = 0; sch = Gdk.Screen.get_default()
    while time.time() - t < DUR:
        r = R.random()
        if r < .45 and len(ap) < 40: w = Gtk.Window(title=R.choice(['a', 'Titolo <b>&', 'x' * 3000, '漢字 😀', '']) + str(n)); w.set_default_size(R.randrange(1, 900), R.randrange(1, 700)); w.set_role('p'); w.show_all(); ap.append(w); n += 1
        elif r < .7 and ap: ap.pop(R.randrange(len(ap))).destroy()
        elif r < .8 and ap: R.choice([lambda w: w.maximize(), lambda w: w.iconify(), lambda w: w.fullscreen(), lambda w: w.unfullscreen(), lambda w: w.resize(R.randrange(1, 2000), R.randrange(1, 2000)), lambda w: w.present(), lambda w: w.set_urgency_hint(True), lambda w: w.set_title('nuovo')])(R.choice(ap))
        elif r < .9: S.Popen([B + 'vetro-finestre', R.choice('sinistra destra piena libera gira-sinistra gira-centro in-tre allarga stringi altra terzo-centro'.split())], stdout=er, stderr=er)
        elif r < .95: S.run(['xdotool', 'set_desktop', str(R.randrange(4))])
        else: dbus(R.choice(['panoramica', 'finestra-dopo', 'finestra-prima']))
        dormi(R.choice([0, .01, .03]))
    [w.destroy() for w in ap]; print('  finestre aperte:', n); fine_parte('finestre', m)
if 'raffiche' in parti:
    m = pss(figlio()); b = Gio.bus_get_sync(Gio.BusType.SESSION); cb = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD); t = time.time(); n = 0; V = GLib.Variant
    while time.time() - t < DUR:
        for _ in range(10):
            h = R.choice([{}, {'urgency': V('y', R.randrange(9))}, {'image-data': V('(iiibiiay)', (R.choice([64, -1, 2**30]), 64, 192, False, 8, 3, bytes(12288)))}, {'value': V('i', R.randrange(-9, 999))}, {'image-path': V('s', '/dev/zero')}, {'desktop-entry': V('s', '../../etc')}])
            b.call('org.freedesktop.Notifications', '/org/freedesktop/Notifications', 'org.freedesktop.Notifications', 'Notify', V('(susssasa{sv}i)', ('S', R.choice([0, 0, n, 4294967295]), R.choice(['', 'firefox', '/dev/zero', 'x' * 9000]), 'T' * R.choice([0, 9, 20000]), R.choice(['<b>', '&', 'ok', '\n' * 3000, '<a href="x">']), ['a'] * R.choice([0, 1, 2, 41]), h, R.choice([-1, 0, 1, 2**31 - 1]))), None, 0, 2000, None, None); n += 1
        if R.random() < .3: cb.set_text(R.choice(['', ' ', '\n', 'testo %d' % n, 'z' * 3000000, '漢' * 99999]), -1)
        elif R.random() < .1: from gi.repository import GdkPixbuf as Gp; p = Gp.Pixbuf.new(0, True, 8, R.choice([1, 3000]), R.choice([1, 2000])); p.fill(R.getrandbits(32)); cb.set_image(p)
        if R.random() < .1: dbus(R.choice(['notifiche', 'appunti']))
        dormi(.03)
    print('  notifiche:', n); fine_parte('raffiche', m)
if 'file' in parti:
    m = pss(figlio()); buono = open(INI).read(); t = time.time(); n = 0; mis = [(1280, 800), (800, 600), (1024, 768), (640, 480), (1600, 900)]; c = O + '/c/vetro/'; testi = {f: open(f'{Q}/conf/{f}').read() for f in ('sfondo.ini', 'finestre.ini')}; testi['pannello.ini'] = buono; testi['regole.ini'] = '[regole]\nfirefox=2|piena\n'; testi['ambienti.ini'] = '[Studio]\nposizione=alto\nsfondo=onde\n'
    def guasta(s):
        r = R.random()
        if r < .2: return s[:R.randrange(len(s))]
        if r < .35: return ''.join(chr(R.randrange(1, 255)) for _ in range(500))
        if r < .8: g = s.split('\n'); i = [k for k, l in enumerate(g) if '=' in l and not l.startswith('#')]; k = R.choice(i); g[k] = g[k].split('=')[0] + '=' + R.choice(['', '-1', '99999999999', 'nan', 'inf', '%s%n%s', 'x' * 5000, '|,;|', 'si', '../../x', 'orologio,' * 40, '#zzz', '0', '1e99', '漢']); return '\n'.join(g)
        return s
    while time.time() - t < DUR:
        f = R.choice(list(testi)); s = guasta(testi[f]); open(c + f + '~', 'wb').write(s.encode('utf-8' if R.random() < .7 else 'latin-1', 'replace')); os.replace(c + f + '~', c + f); n += 1
        if R.random() < .08: S.run(['xrandr', '-s', '%dx%d' % R.choice(mis)], stderr=S.DEVNULL)
        if R.random() < .2: dbus(R.choice(AZ))
        dormi(R.choice([.02, .1, .5]))
    S.run(['xrandr', '-s', '1280x800'], stderr=S.DEVNULL); [open(c + f, 'w').write(s) for f, s in testi.items()]; dormi(2.5); print('  file:', n); fine_parte('file', m)
if 'scene' in parti:
    m = pss(figlio()); el = ['boh', ''] + [l.split('|')[0] for l in S.run([B + 'vetro-sfondo', '--elenco'], capture_output=True, text=True).stdout.splitlines()]; pr2 = []; t = time.time(); n = 0
    while time.time() - t < DUR: open(O + '/c/vetro/sfondo.ini', 'w').write(f'[sfondo]\nstile={R.choice(el)}\nfps={R.choice([5, 60, 240])}\nvelocita={R.choice([.1, 1, 9])}\nintensita={R.choice([0, 1, 9])}\n'); n += 1; dormi(R.choice([.05, .3, .9]))
    print('  cambi di scena:', n, 'di', len(el)); fine_parte('scene', m)
if 'finestrelle' in parti:      # impostazioni, cattura, contagocce, registrazione delle scorciatoie
    m = pss(figlio()); t = time.time(); n = 0; q = None; morti = []; nomi = [('vetro-pannello', '--preferenze'), ('vetro-pannello', '--preferenze'), ('vetro-cattura',), ('vetro-cattura', 'colore')]
    while time.time() - t < DUR:
        if q is None or q.poll() is not None or R.random() < .004:
            if q: r = q.poll(); (r is None and q.terminate()); q.wait(5); r is not None and r < 0 and morti.append((a, r))
            a = R.choice(nomi); q = S.Popen([B + a[0], *a[1:]], env=amb, stdout=er, stderr=er); n += 1; dormi(1)
        r = R.random()
        if r < .55: muovi(R.randrange(150, 1130), R.randrange(60, 740)); preme(R.choice([1, 1, 1, 1, 3, 4, 5]))
        elif r < .8: tasto(R.choice([0xff09, 0xff51, 0xff52, 0xff53, 0xff54, 0xff0d, 0x20, 0xffff, 0xff50, 0xff57]))
        elif r < .97: tasto(ord(R.choice('abcxyz0159')))
        else: tasto(0xff1b)
        dormi(R.choice([.005, .03, .1]))
    q.poll() is None and q.terminate(); q.wait(5); print('  aperture:', n); esito('finestrelle: nessun programma caduto', [], morti); fine_parte('finestrelle', m)
print('righe strane:', *sorted({l.split(': ', 1)[-1].strip()[:140] for l in open(LOG, errors='replace') if 'CRITICAL' in l or 'BadWindow' in l or 'assert' in l})[:12], sep='\n  ')
for q in pr.values(): q.terminate()
fine(wm)
