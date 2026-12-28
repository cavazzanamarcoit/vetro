# SPDX-License-Identifier: GPL-3.0-only
"""Icone rifatte a mano. f.vetro = forma di vetro col bordo acceso, f.solido = piena, f.linea = tratto.
Foglio di 64x64; i colori passano da acceso() dove serve, quindi restano nella tavolozza."""
BI, GR, LI, AZ, VE, AR, RO, GI, CI, NE = 'f5f4f2', '9a9aa6', 'a9a2ea', '6fb4f5', '7fcf8a', 'f0a366', 'f58f86', 'ecc76a', '62cdc8', '24252d'
DISEGNI = {}
def icona(*nomi, g='apps'):
    def r(fn):
        for n in nomi: DISEGNI[g, n] = fn
        return fn
    return r
def tondo(x, y, r): return f'M{x-r} {y}a{r} {r} 0 1 1 {2*r} 0a{r} {r} 0 1 1 {-2*r} 0Z'
def riq(x, y, w, h, r): return f'M{x+r} {y}H{x+w-r}a{r} {r} 0 0 1 {r} {r}V{y+h-r}a{r} {r} 0 0 1 {-r} {r}H{x+r}a{r} {r} 0 0 1 {-r} {-r}V{y+r}a{r} {r} 0 0 1 {r} {-r}Z'

@icona('thunderbird', 'org.mozilla.Thunderbird', 'mozilla-thunderbird')
def _(f):
    f.vetro('M50 9C44 6 36 5 30 8 24 6 17 8 13 13 6 20 4 30 7 40 10 52 20 60 33 60 48 60 60 49 60 34 60 28 58 23 55 19 57 17 58 14 57 12 54 13 52 12 50 9Z', '4f9bf0')
    f.solido(riq(17, 27, 31, 22, 4), BI); f.linea('M20 31 32.500 41 45 31', '3b6fae', f.w * 1.2)
    f.solido(tondo(45, 16, 1.900 + f.w * .2), BI)
def cestino(f):
    f.vetro('M13 18H51L47.500 54.500A6 6 0 0 1 41.500 60H22.500A6 6 0 0 1 16.500 54.500Z', GR)
    f.linea('M9 17H55M25 16V12A4 4 0 0 1 29 8H35A4 4 0 0 1 39 12V16', 'b9b9c4', f.w * 1.35)
    if f.w > 3: f.linea('M26 29 27 49M38 29 37 49', 'b9b9c4', 4)
    else: f.linea('M24 27 25.500 51M32 27V51M40 27 38.500 51', 'b9b9c4', 3)
icona('user-trash', g='places')(cestino)
@icona('user-trash-full', g='places')
def _(f):
    f.vetro('M17 20 21 7 33 10 37 5 47 9 47 20Z', BI); f.vetro('M12 20H52L48 54.500A6 6 0 0 1 42 60H22A6 6 0 0 1 16 54.500Z', AR)
    if f.w > 3: f.linea('M26 31 27 49M38 31 37 49', AR, 4)
    else: f.linea('M24 29 25.500 51M32 29V51M40 29 38.500 51', AR, 3)
@icona('signal-desktop', 'signal', 'org.signal.Signal')
def _(f): f.vetro('M32 5A27 27 0 0 1 32 59C27.500 59 23 58 19 56L7 59 10 47A27 27 0 0 1 32 5Z', '5b8ff0'); f.solido('M32 15A17 17 0 1 1 23.500 46.800L16 49 18 41A17 17 0 0 1 32 15Z', BI)
@icona('krita', 'org.kde.krita', 'calligrakrita')
def _(f):
    f.vetro(tondo(32, 32, 27), 'c98be0'); f.linea('M14 40A20 20 0 0 0 40 50', CI, 5); f.linea('M50 40A20 20 0 0 0 50 25', GI, 5)
    f.solido('M10 9C24 13 38 24 43 33L36 40C27 35 15 22 10 9Z', BI); f.solido('M39 41 44 36C50 38 51 45 49 50 44 50 39 47 39 41Z', AR)
@icona('obs', 'com.obsproject.Studio', 'obs-studio')
def _(f):
    f.vetro(tondo(32, 32, 27), GR)
    for a in (0, 120, 240): f.linea('M32 32C24 30 21 22 25 15 33 13 41 18 41 25', BI, max(3.400, f.w), f' transform="rotate({a} 32 32)"')
@icona('gimp', 'org.gimp.GIMP')
def _(f):
    f.vetro('M9 27C17 27 20 22 27 23 33 24 39 21 43 16 47 12 52 9 56 8 58 20 56 33 50 41 43 50 31 53 22 48 14 44 9 36 9 27Z', 'b8a47e')
    for x in (26, 40): f.solido(tondo(x, 30, 6.500), BI); f.solido(tondo(x + 1, 31, 3), NE)
    f.solido(tondo(11, 32, 6), '8a8a96'); f.linea('M33 43 48 53', AR, 4); f.solido('M46 50 58 60C52 61 46 58 44 54Z', BI)
@icona('minecraft', 'minecraft-launcher', 'com.mojang.Minecraft')
def _(f):
    f.vetro('M32 5 57 18V46L32 59 7 46V18Z', 'b98a62'); f.solido('M32 5 57 18 32 31 7 18Z', VE); f.linea('M32 31V58', 'd9a878', f.w)
    f.solido('M7 18 32 31V38L25 34V30L19 27V32L13 29V25L7 22ZM57 18 32 31V36L38 33V38L45 34V28L51 25V29L57 26Z', '64b070')
@icona('lutris', 'net.lutris.Lutris')
def _(f):
    f.vetro(tondo(32, 32, 27), AR); f.linea('M45 22C38 14 24 15 18 24 12 34 18 46 29 48 39 50 46 43 45 36 44 30 36 28 32 32 29 35 31 40 35 40', BI, max(4, f.w)); f.solido(tondo(46, 23, 4), BI)
@icona('htop', 'btop', 'bashtop')
def _(f):
    f.vetro(riq(5, 7, 54, 50, 8), GR)
    for i, (c, l) in enumerate(((VE, 30), (AZ, 20), (AR, 25), (VE, 12))): y = 18 + i * 9.300; f.linea(f'M15 {y}H{15+l}', c, 4.500)
@icona('audacity', 'org.audacityteam.Audacity')
def _(f):
    f.linea('M12 38V32A20 20 0 0 1 52 32V38', AZ, f.w * 1.5); f.vetro(riq(6, 35, 12, 21, 5), AZ); f.vetro(riq(46, 35, 12, 21, 5), AZ); f.linea('M24 41V49M29 35V54M35 38V52M40 42V48', AR, 3.600)
@icona('eog', 'org.gnome.eog', 'xviewer', 'org.x.viewer', 'image-viewer', 'org.xfce.ristretto', 'ristretto')
def _(f):
    f.vetro(riq(5, 9, 54, 46, 8), CI); f.solido('M11 48 24 28 33 41 40 33 53 48Z', BI); f.solido(tondo(43, 21, 5), GI)
@icona('accessories-text-editor', 'xed', 'org.x.editor', 'gedit', 'org.gnome.gedit', 'mousepad', 'org.xfce.mousepad', 'text-editor')
def _(f):
    f.vetro(riq(9, 5, 42, 54, 7), 'c9c8d6'); f.linea('M18 18H42M18 28H38M18 38H29', 'c9c8d6', max(3, f.w)); f.vetro('M33 45 52 26A4.500 4.500 0 0 1 59 33L40 52 31 54Z', AR)
@icona('computer', 'video-display', 'computer-laptop', g='devices')
def _(f): f.vetro(riq(5, 9, 54, 37, 6), AZ); f.linea('M32 47V54M21 56H43', AZ, f.w * 1.5)
DISEGNI['apps', 'computer'] = DISEGNI['devices', 'computer']
@icona('phone', 'smartphone', 'phone-android-google', g='devices')
def _(f): f.vetro(riq(15, 4, 34, 56, 8), LI); f.linea('M27 52H37', BI, max(3, f.w)); f.solido(tondo(32, 11, 1.800), LI)
@icona('user-desktop', g='places')
def _(f): f.vetro(riq(5, 9, 54, 46, 8), LI); f.linea('M22 47H42', BI, 5)
@icona('drive-harddisk', g='devices')
def _(f): f.vetro(riq(10, 5, 44, 54, 8), GR); f.linea(tondo(32, 27, 13), 'c9c8d6', f.w); f.solido(tondo(32, 27, 4), BI); f.linea('M20 50H34', GR, 3.500); f.solido(tondo(44, 50, 2.600), VE)
@icona('drive-removable-media', 'drive-removable-media-usb', 'media-removable', 'media-flash', g='devices')
def _(f): f.solido(riq(22, 4, 20, 15, 3), 'c9c8d6'); f.solido('M27 9H30V13H27ZM34 9H37V13H34Z', NE); f.vetro(riq(15, 17, 34, 43, 8), AZ); f.linea('M32 28V48M25 35 32 28 39 35', BI, max(3.500, f.w))
@icona('vetro-impostazioni', 'preferences-desktop-theme')
def _(f):
    f.vetro(riq(5, 5, 54, 54, 15), LI)
    for y, x, c in ((20, 41, AZ), (32, 24, BI), (44, 36, LI)): f.linea(f'M16 {y}H48', '6d6b86', max(3, f.w * .8)); f.solido(tondo(x, y, 5.200), c)
@icona('package', 'package-x-generic', 'gnome-package')
def _(f): f.vetro('M32 5 57 18V46L32 59 7 46V18Z', AR); f.linea('M8 18.500 32 31 56 18.500M32 31V58M20 12 44 24.500V33', AR, f.w)
DISEGNI['mimetypes', 'package-x-generic'] = DISEGNI['apps', 'package']
@icona('avatar-default', 'system-users', 'config-users', 'user-info')
def _(f): f.vetro(tondo(32, 32, 27), LI); f.solido(tondo(32, 25, 9), BI); f.solido('M15 48C17 39 24 37 32 37S47 39 49 48A24 24 0 0 1 15 48Z', BI)
@icona('system-run')
def _(f): f.vetro(riq(5, 9, 54, 46, 8), VE); f.solido('M25 20 45 32 25 44Z', BI)
@icona('mintchat')
def _(f): f.vetro('M13 8H51A8 8 0 0 1 59 16V40A8 8 0 0 1 51 48H30L17 58V48H13A8 8 0 0 1 5 40V16A8 8 0 0 1 13 8Z', VE); [f.solido(tondo(x, 28, 4), BI) for x in (19, 32, 45)]
@icona('fingwit')
def _(f): f.vetro(riq(5, 5, 54, 54, 15), CI); [f.linea(d, BI, max(2.600, f.w * .8)) for d in ('M18 38V31A14 14 0 0 1 46 31V38', 'M25 47V31A7 7 0 0 1 39 31V41', 'M32 31V51')]
@icona('mintsysadm', 'gnome-online-accounts-gtk')
def _(f): f.vetro(tondo(32, 32, 27), AZ); f.linea(tondo(32, 32, 9), BI, max(4, f.w)); f.linea('M32 14V20M32 44V50M14 32H20M44 32H50M19.300 19.300 23.500 23.500M40.500 40.500 44.700 44.700M44.700 19.300 40.500 23.500M23.500 40.500 19.300 44.700', BI, max(4, f.w))
@icona('gnome-joystick', 'gnome-amusements')
def _(f): f.vetro('M18 17H46C56 17 60 32 59 43 58 52 49 52 45 44H19C15 52 6 52 5 43 4 32 8 17 18 17Z', RO); f.linea('M20 25V35M15 30H25', BI, 4); f.solido(tondo(42, 34, 3), BI); f.solido(tondo(48, 27, 3), BI)
@icona('weather-storm')
def _(f): f.vetro('M18 42A13 13 0 0 1 16 16.500 17 17 0 0 1 48 19 11.500 11.500 0 0 1 48 42Z', AZ); f.solido('M34 28 22 46H31L28 60 42 40H33L38 28Z', GI)
@icona('dialog-information')
def _(f): f.vetro(tondo(32, 32, 27), AZ); f.solido(tondo(32, 19, 3.500), BI); f.linea('M32 30V46', BI, 6)
