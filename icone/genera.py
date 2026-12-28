#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tema di icone Vetro: contorno acceso, interno di vetro scuro, dettagli pieni.
Ricavato da Papirus (GPL-3, Papirus Development Team); disegni.py contiene le icone rifatte a mano.

genera.py CARTELLA                 crea il tema completo in CARTELLA
genera.py --foglio FILE.png NOMI   disegna un foglio di prova (NOMI: gruppo/nome, senza gruppo = apps)
"""
import math, os, re, sys
import xml.etree.ElementTree as ET
ORIG = '/usr/share/icons/Papirus/64x64'
GRUPPI = ('apps', 'places', 'mimetypes', 'devices')
MISURE = {'grandi': 2.2, 'piccole': 3.6}      # spessore del contorno su 64: a 16-28 px serve piu grosso
N = '{http://www.w3.org/2000/svg}'

# ---------- colore: OKLCH, dove luce e saturazione corrispondono a cio che si vede ----------
def lch(h):
    r, g, b = (((v / 255 + .055) / 1.055) ** 2.4 if v > 10 else v / 255 / 12.92 for v in (int(h[i:i + 2], 16) for i in (0, 2, 4)))
    l, m, s = (x ** (1 / 3) for x in (.4122 * r + .5363 * g + .0515 * b, .2119 * r + .6807 * g + .1074 * b, .0883 * r + .2817 * g + .6300 * b))
    L, a, B = .2105 * l + .7936 * m - .0041 * s, 1.9780 * l - 2.4286 * m + .4506 * s, .0259 * l + .7828 * m - .8087 * s
    return L, math.hypot(a, B), math.degrees(math.atan2(B, a)) % 360
def esa(L, C, H):
    a, b = C * math.cos(math.radians(H)), C * math.sin(math.radians(H))
    l, m, s = (L + .3963 * a + .2158 * b) ** 3, (L - .1056 * a - .0639 * b) ** 3, (L - .0895 * a - 1.2915 * b) ** 3
    o = (4.0767 * l - 3.3077 * m + .2310 * s, -1.2684 * l + 2.6098 * m - .3413 * s, -.0042 * l - .7034 * m + 1.7076 * s)
    return ''.join('%02x' % max(0, min(255, round(255 * (12.92 * v if v <= .0031308 else 1.055 * v ** (1 / 2.4) - .055)))) for v in (max(0, x) for x in o))
def acceso(h):
    L, C, H = lch(h)
    if C < .03: return 'f5f4f2' if L > .88 else esa(max(.74, min(L, .86)), .012, 285)
    return esa(max(.77, min(L, .88)), min(C, .125), H)
def scuro(h, k):       # il vetro: buio, appena tinto
    L, C, H = lch(h); return esa(k, min(C * .55, .055) if C >= .03 else .012, H if C >= .03 else 285)

# ---------- geometria: contorni come elenchi di punti ----------
def arco(x0, y0, rx, ry, rot, big, sw, x, y):
    if not rx or not ry or (x0 == x and y0 == y): return [(x, y)]
    rx, ry, f = abs(rx), abs(ry), math.radians(rot); c, s = math.cos(f), math.sin(f)
    dx, dy = (x0 - x) / 2, (y0 - y) / 2; u, v = c * dx + s * dy, -s * dx + c * dy
    k = (u / rx) ** 2 + (v / ry) ** 2
    if k > 1: rx, ry = rx * k ** .5, ry * k ** .5
    q = max(0, (rx * ry) ** 2 - (rx * v) ** 2 - (ry * u) ** 2) / ((rx * v) ** 2 + (ry * u) ** 2 or 1); q = q ** .5 * (-1 if big == sw else 1)
    a, b = q * rx * v / ry, -q * ry * u / rx; cx, cy = c * a - s * b + (x0 + x) / 2, s * a + c * b + (y0 + y) / 2
    t0, t1 = math.atan2((v - b) / ry, (u - a) / rx), math.atan2((-v - b) / ry, (-u - a) / rx); d = t1 - t0
    if sw and d < 0: d += 2 * math.pi
    if not sw and d > 0: d -= 2 * math.pi
    return [(cx + rx * math.cos(t0 + d * i / 10) * c - ry * math.sin(t0 + d * i / 10) * s, cy + rx * math.cos(t0 + d * i / 10) * s + ry * math.sin(t0 + d * i / 10) * c) for i in range(1, 11)]
def punti(d):
    out, p, x, y, sx, sy, cm, ox, oy = [], [], 0, 0, 0, 0, '', 0, 0
    pos = 0; num = re.compile(r'[\s,]*([-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?)'); let = re.compile(r'[\s,]*([a-zA-Z])'); flag = re.compile(r'[\s,]*([01])')
    def n(k):
        nonlocal pos; r = []
        for i in range(k):
            m = (flag if cm in 'Aa' and i in (3, 4) else num).match(d, pos)
            if not m: raise ValueError
            r.append(float(m.group(1))); pos = m.end()
        return r
    while True:
        m = let.match(d, pos)
        if m: cm = m.group(1); pos = m.end()
        elif not num.match(d, pos): break
        r = cm.islower(); X, Y = (x, y) if r else (0, 0); C = cm.upper()
        try:
            if C == 'Z':
                x, y = sx, sy
                if p: out.append(p); p = [(x, y)]
                cm = ' '; continue
            if C == 'M':
                if len(p) > 1: out.append(p)
                a, b = n(2); x, y = sx, sy = X + a, Y + b; p = [(x, y)]; cm = 'l' if r else 'L'
            elif C == 'L': a, b = n(2); x, y = X + a, Y + b; p.append((x, y))
            elif C == 'H': x = X + n(1)[0]; p.append((x, y))
            elif C == 'V': y = Y + n(1)[0]; p.append((x, y))
            elif C in 'CSQT':
                if C == 'C': a = n(6)
                elif C == 'S': a = n(4)
                elif C == 'Q': a = n(4)
                else: a = n(2)
                a = [v + (X if i % 2 == 0 else Y) for i, v in enumerate(a)]
                if C == 'S': a = [2 * x - ox, 2 * y - oy] + a
                if C == 'T': a = [2 * x - ox, 2 * y - oy] + a
                b = [(x, y)] + [(a[i], a[i + 1]) for i in range(0, len(a), 2)]
                for i in range(1, 9):
                    t = i / 8; q = b
                    while len(q) > 1: q = [((1 - t) * u[0] + t * v[0], (1 - t) * u[1] + t * v[1]) for u, v in zip(q, q[1:])]
                    p.append(q[0])
                (ox, oy), (x, y) = b[-2], b[-1]; continue
            elif C == 'A': a = n(7); q = arco(x, y, *a[:5], X + a[5], Y + a[6]); p += q; x, y = X + a[5], Y + a[6]
            else: break
        except ValueError: break
        ox, oy = x, y
    if len(p) > 1: out.append(p)
    return out
def matrice(t):
    M = (1, 0, 0, 1, 0, 0)
    for f, a in re.findall(r'(\w+)\s*\(([^)]*)\)', t or ''):
        a = [float(v) for v in re.split(r'[\s,]+', a.strip())]
        if f == 'matrix': m = tuple(a)
        elif f == 'translate': m = (1, 0, 0, 1, a[0], a[1] if len(a) > 1 else 0)
        elif f == 'scale': m = (a[0], 0, 0, a[-1], 0, 0)
        elif f == 'rotate':
            c, s = math.cos(math.radians(a[0])), math.sin(math.radians(a[0])); u, v = (a[1], a[2]) if len(a) > 2 else (0, 0)
            m = (c, s, -s, c, u - c * u + s * v, v - s * u - c * v)
        else: continue
        A, B = M, m; M = (A[0] * B[0] + A[2] * B[1], A[1] * B[0] + A[3] * B[1], A[0] * B[2] + A[2] * B[3], A[1] * B[2] + A[3] * B[3], A[0] * B[4] + A[2] * B[5] + A[4], A[1] * B[4] + A[3] * B[5] + A[5])
    return M
def area(p): return abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1]))) / 2

class Forma: pass
def forme(svg):
    """Le forme disegnate, dal basso in alto, senza ombre e riflessi."""
    r = ET.fromstring(svg); out = []; ids = {e.get('id'): e for e in r.iter() if e.get('id')}
    sfum = {m[0]: m[1] for m in re.findall(r'id="([^"]+)"[^>]*>(?:(?!</(?:linear|radial)Gradient).)*?stop-color[:=]\s*"?#([0-9a-fA-F]{6})', svg, re.S)}
    def col(v, manca):
        v = (v or manca).strip()
        if v in ('none', 'transparent'): return None
        v = {'white': 'fff', 'black': '000', 'currentColor': 'b8b8c0'}.get(v, v)
        m = re.match(r'url\([\'"]?#(.+?)[\'"]?\)', v)
        if m:
            e = ids.get(m.group(1)); rif = e is not None and (e.get('{http://www.w3.org/1999/xlink}href') or '')[1:]
            v = sfum.get(m.group(1)) or sfum.get(rif) or '8a8a98'
        h = v.lstrip('#').lower(); h = ''.join(c * 2 for c in h) if len(h) == 3 else h
        return h[:6] if re.fullmatch('[0-9a-f]{6}([0-9a-f]{2})?', h) else '8a8a98'
    def giu(e, er, tr, op):
        for c in e:
            t = c.tag[len(N):] if c.tag.startswith(N) else ''
            if t in ('defs', 'clipPath', 'mask', 'symbol', ''): continue
            s = dict(er)
            for k in ('fill', 'stroke', 'stroke-width', 'fill-rule', 'fill-opacity', 'stroke-linecap', 'stroke-linejoin', 'display'):
                if k in c.attrib: s[k] = c.get(k)
            st = dict((a.strip(), b.strip()) for a, b in (p.split(':', 1) for p in c.get('style', '').split(';') if ':' in p)); o = float(st.pop('opacity', c.get('opacity', 1))) * op; s.update(st)
            if o < .35 or s.get('display') == 'none': continue
            q = tr + ' ' + (c.get('transform') or '')
            if t in ('g', 'svg', 'a'): giu(c, s, q, o); continue
            if t == 'use':
                z = ids.get((c.get('{http://www.w3.org/1999/xlink}href') or c.get('href') or '')[1:])
                if z is not None: w = ET.Element('w'); w.append(z); giu(w, s, q + f' translate({c.get("x", 0)} {c.get("y", 0)})', o)
                continue
            g = lambda k, d=0: float(re.sub('[a-z%]+$', '', c.get(k, str(d))))
            if t == 'path': d = c.get('d', '')
            elif t == 'rect':
                x, y, w, h = g('x'), g('y'), g('width'), g('height'); rx = min(g('rx', g('ry')), w / 2); ry = min(g('ry', rx), h / 2)
                d = f'M{x+rx} {y}H{x+w-rx}' + (f'A{rx} {ry} 0 0 1 {x+w} {y+ry}V{y+h-ry}A{rx} {ry} 0 0 1 {x+w-rx} {y+h}H{x+rx}A{rx} {ry} 0 0 1 {x} {y+h-ry}V{y+ry}A{rx} {ry} 0 0 1 {x+rx} {y}Z' if rx else f'V{y+h}H{x}Z')
            elif t in ('circle', 'ellipse'):
                rx, ry = (g('r'), g('r')) if t == 'circle' else (g('rx'), g('ry')); x, y = g('cx'), g('cy'); d = f'M{x-rx} {y}A{rx} {ry} 0 1 1 {x+rx} {y}A{rx} {ry} 0 1 1 {x-rx} {y}Z'
            elif t in ('polygon', 'polyline'): d = 'M' + c.get('points', '') + ('Z' if t == 'polygon' else '')
            elif t == 'line': d = f'M{g("x1")} {g("y1")}L{g("x2")} {g("y2")}'
            else: continue
            f = Forma(); f.d, f.t = re.sub(r'\s+', ' ', d.strip()), re.sub(r'\s+', ' ', q.strip()); f.pieno, f.tratto = col(s.get('fill'), '#000'), col(s.get('stroke'), 'none')
            if float(s.get('fill-opacity', 1)) * o < .35: f.pieno = None
            f.w = float(re.sub('[a-z]+$', '', s.get('stroke-width', '1'))); f.cap, f.join, f.regola = s.get('stroke-linecap', 'butt'), s.get('stroke-linejoin', 'miter'), s.get('fill-rule', '')
            M = matrice(f.t); f.scala = math.sqrt(abs(M[0] * M[3] - M[1] * M[2])) or 1
            P = [[(M[0] * x + M[2] * y + M[4], M[1] * x + M[3] * y + M[5]) for x, y in p] for p in punti(f.d)]
            if not P or (not f.pieno and not f.tratto): continue
            xs, ys = [x for p in P for x, _ in p], [y for p in P for _, y in p]; f.r = min(xs), min(ys), max(xs), max(ys)
            if f.r[2] < 1 or f.r[3] < 1 or f.r[0] > 63 or f.r[1] > 63: continue      # fuori dal foglio
            f.r = max(0, f.r[0]), max(0, f.r[1]), min(64, f.r[2]), min(64, f.r[3])
            f.aree = sorted((area(p) for p in P), reverse=True); f.area = f.aree[0] if f.pieno else 0
            out.append(f)
    b = [float(v) for v in re.split(r'[\s,]+', r.get('viewBox', '').strip()) if v]; l = float(re.sub('[a-z%]+$', '', r.get('width', '64')) or 64)
    if len(b) != 4: b = [0, 0, l, l]
    k = 64 / max(b[2], b[3]); giu(r, {}, '' if b == [0, 0, 64, 64] else f'scale({k:g}) translate({-b[0]:g} {-b[1]:g})', 1); return out

# ---------- disegno ----------
TESTA = '<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">'
class Foglio:
    """Raccoglie le forme e le sfumature del vetro."""
    def __init__(s, w): s.w, s.o, s.s = w, [], {}
    def vetro(s, d, h, w=None, extra=''):
        i = s.s.setdefault(h, 'v%d' % len(s.s)); s.o.append(f'<path d="{d}" fill="url(#{i})" stroke="#{acceso(h)}" stroke-width="{round(w or s.w, 2)}" stroke-linejoin="round"{extra}/>')
    def solido(s, d, h, extra=''): s.o.append(f'<path d="{d}" fill="#{h}"{extra}/>')
    def linea(s, d, h, w, extra=''): s.o.append(f'<path d="{d}" fill="none" stroke="#{h}" stroke-width="{round(w, 2)}" stroke-linecap="round" stroke-linejoin="round"{extra}/>')
    def svg(s):
        g = ''.join(f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="0" y1="4" x2="0" y2="60"><stop offset="0" stop-color="#{scuro(h, .41)}"/><stop offset="1" stop-color="#{scuro(h, .25)}"/></linearGradient>' for h, i in s.s.items())
        return f'{TESTA}<defs>{g}</defs>{"".join(s.o)}</svg>'

def contorno(svg, w):
    F = forme(svg); fo = Foglio(w)
    if not F: return None
    x0, y0, x1, y1 = min(f.r[0] for f in F), min(f.r[1] for f in F), max(f.r[2] for f in F), max(f.r[3] for f in F); T = max(1, (x1 - x0) * (y1 - y0)); fatti = []
    for f in F:
        ex = (f' transform="{f.t}"' if f.t else '') + (f' fill-rule="{f.regola}"' if f.regola == 'evenodd' else '')
        k = f.pieno or f.tratto; L, C, H = lch(k); cx, cy = (f.r[0] + f.r[2]) / 2, (f.r[1] + f.r[3]) / 2
        sotto = next((g for g in reversed(fatti) if g.r[0] <= cx <= g.r[2] and g.r[1] <= cy <= g.r[3]), None)
        chiaro = L > .88 and C < .05
        f.vetro = bool(f.pieno) and f.area > (.5 if chiaro and fatti else .16) * T and len([a for a in f.aree if a > .02 * T]) <= 2
        if w > 3 and f.pieno and not f.vetro and f.area < .004 * T and fatti: continue
        f.tinta = k
        if f.vetro: fo.vetro(f.d, k, w / f.scala, ex)
        else:
            c = acceso(k)
            if sotto is not None and not sotto.vetro and lch(sotto.tinta)[0] - L > .12: c = scuro(k, .27)       # scuro su pieno chiaro: resta scuro
            if f.pieno: fo.solido(f.d, c, ex)
            if f.tratto and not f.pieno: fo.o.append(f'<path d="{f.d}" fill="none" stroke="#{c}" stroke-width="{f.w}" stroke-linecap="{f.cap}" stroke-linejoin="{f.join}"{ex}/>')
        fatti.append(f)
    return fo.svg()

BLU = '5294e2'
def cartella(svg, w):
    """Le cartelle di Papirus hanno tutte la stessa forma: cambiano colore e simbolo."""
    F = forme(svg); fronte = [i for i, f in enumerate(F) if abs(f.r[0] - 4) < .3 and abs(f.r[2] - 60) < .3 and 19.5 < f.r[1] < 22.5 and abs(f.r[3] - 57) < .6]
    if not fronte or len(F) < 3: return None
    i = fronte[0]; h = F[i].pieno or BLU; h = 'a9a2ea' if h == BLU else h; fo = Foglio(w); m = w / 2 + 3
    fo.vetro(f'M{m} 46V15a6.5 6.5 0 0 1 6.5-6.5H22c4 0 5 5.5 9 5.5H{57.5-w/2}a6.5 6.5 0 0 1 6.5 6.5V46Z'.replace('H%s' % (57.5 - w / 2), 'H%s' % (64 - m - 6.5)), h)
    fo.vetro(f'M{m+6.5} 21.5H{64-m-6.5}a6.5 6.5 0 0 1 6.5 6.5V49.5a6.5 6.5 0 0 1 -6.5 6.5H{m+6.5}a6.5 6.5 0 0 1 -6.5 -6.5V28a6.5 6.5 0 0 1 6.5 -6.5Z', h)
    for f in F[i + 1:]:
        ex = f' transform="{f.t}"' if f.t else ''; c = acceso(h) if f.pieno and lch(f.pieno)[0] < .6 or not f.pieno else 'f5f4f2'
        c = 'f5f4f2'
        if f.pieno: fo.solido(f.d, c, ex + (' fill-rule="evenodd"' if f.regola == 'evenodd' else ''))
        else: fo.o.append(f'<path d="{f.d}" fill="none" stroke="#{c}" stroke-width="{f.w}" stroke-linecap="{f.cap}" stroke-linejoin="{f.join}"{ex}/>')
    return fo.svg()

try: from disegni import DISEGNI
except ImportError: DISEGNI = {}
def icona(g, x, w):
    if (g, x) in DISEGNI: fo = Foglio(w); DISEGNI[g, x](fo); return fo.svg()
    svg = open(f'{ORIG}/{g}/{x}.svg', encoding='utf-8').read()
    return (cartella(svg, w) if g == 'places' else None) or contorno(svg, w)

def foglio(dove, nomi):
    import gi, io; gi.require_version('GdkPixbuf', '2.0')
    from gi.repository import GdkPixbuf
    from PIL import Image, ImageDraw
    def dis(svg, n):
        l = GdkPixbuf.PixbufLoader.new_with_type('svg'); l.set_size(n, n); l.write(svg.encode()); l.close(); return Image.open(io.BytesIO(l.get_pixbuf().save_to_bufferv('png', [], [])[1])).convert('RGBA')
    nomi = [(n.split('/') if '/' in n else ['apps', n]) for n in nomi]; nomi = [n for n in nomi if os.path.exists(f'{ORIG}/{n[0]}/{n[1]}.svg') or tuple(n) in DISEGNI or print('manca', n)]
    c = 14; o = Image.new('RGBA', (126 * c + 20, 134 * ((len(nomi) + c - 1) // c) + 16), (22, 23, 29, 255)); d = ImageDraw.Draw(o)
    for k, (g, x) in enumerate(nomi):
        X, Y = 16 + k % c * 126, 12 + k // c * 134
        if (g, x) not in DISEGNI: v = os.path.realpath(f'{ORIG}/{g}/{x}.svg'); g, x = os.path.basename(os.path.dirname(v)), os.path.basename(v)[:-4]
        o.alpha_composite(dis(icona(g, x, MISURE['grandi']), 80), (X, Y)); o.alpha_composite(dis(icona(g, x, MISURE['piccole']), 24), (X + 86, Y + 54)); d.text((X, Y + 88), x[:19], fill=(130, 130, 140))
    o.convert('RGB').save(dove)
def scrivi(a):
    g, x, via = a; err = None
    try:
        for m, w in MISURE.items():
            v = icona(g, x, w)
            if not v: raise ValueError('nessuna forma')
            open(f'{via}/{m}/{g}/{x}.svg', 'w', encoding='utf-8').write(v)
    except Exception as e: err = f'{g}/{x}: {type(e).__name__} {e}'
    return g, x, err
def tema(via):
    from multiprocessing import Pool
    os.makedirs(via)
    for m in MISURE:
        for g in GRUPPI: os.makedirs(f'{via}/{m}/{g}')
    veri, alias = set(DISEGNI), {}
    for g in GRUPPI:
        for n in os.listdir(f'{ORIG}/{g}'):
            if not n.endswith('.svg') or (g, n[:-4]) in DISEGNI: continue
            v = os.path.realpath(f'{ORIG}/{g}/{n}'); k = os.path.basename(os.path.dirname(v)), os.path.basename(v)[:-4]
            if k == (g, n[:-4]): veri.add(k)
            elif k[0] in GRUPPI: alias[g, n[:-4]] = k
    with Pool() as p: r = p.map(scrivi, [(g, x, via) for g, x in sorted(veri)], 20)
    male = {(g, x) for g, x, e in r if e}; print(*[e for _, _, e in r if e], sep='\n')
    n = 0
    for (g, x), (h, y) in alias.items():
        if (h, y) in male or (h, y) not in veri: continue
        n += 1
        for m in MISURE: os.symlink(f'{y}.svg' if g == h else f'../{h}/{y}.svg', f'{via}/{m}/{g}/{x}.svg')
    C = {'apps': 'Applications', 'places': 'Places', 'mimetypes': 'MimeTypes', 'devices': 'Devices'}; D = [(m, g) for m in MISURE for g in GRUPPI]
    with open(f'{via}/index.theme', 'w') as f:
        f.write('[Icon Theme]\nName=Vetro\nComment=Contorno acceso su vetro scuro, da Papirus\nInherits=Papirus-Dark,Mint-Y,Adwaita,hicolor\nExample=folder\nDirectories=' + ','.join(f'{m}/{g}' for m, g in D) + '\n')
        for m, g in D: f.write(f'\n[{m}/{g}]\nContext={C[g]}\nType=Scalable\n' + ('Size=24\nMinSize=8\nMaxSize=28\n' if m == 'piccole' else 'Size=64\nMinSize=29\nMaxSize=1024\n'))
    open(f'{via}/AUTORI', 'w').write('Icone Vetro: opera derivata da Papirus, modificata nel 2026 (contorni, colori, icone rifatte).\nPapirus: Copyright 2016-2024 Papirus Development Team, Alexey Varfolomeev, Sergei Eremenko\nhttps://github.com/PapirusDevelopmentTeam/papirus-icon-theme\nCon parti da Paper (Sam Hewitt), Numix (Numix Project), elementary+ (collaboratori di elementaryPlus).\nLicenza: GPL-3, testo in LICENZA. Sorgenti: icone/genera.py e icone/disegni.py di Vetro.\nI marchi appartengono ai rispettivi proprietari.\n')
    if os.path.exists('/usr/share/common-licenses/GPL-3'): import shutil; shutil.copy('/usr/share/common-licenses/GPL-3', f'{via}/LICENZA')
    print(f'{len(veri) - len(male)} disegni, {n} altri nomi, {len(male)} scartati')
if __name__ == '__main__':
    if len(sys.argv) > 3 and sys.argv[1] == '--foglio': foglio(sys.argv[2], sys.argv[3:])
    elif len(sys.argv) == 2 and sys.argv[1][0] != '-': tema(sys.argv[1])
    else: print(__doc__)
