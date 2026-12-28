#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Disegna ogni icona del tema: segnala quelle rotte, quasi vuote o i collegamenti spezzati. Uso: icone.py CARTELLA"""
import os, sys, gi
gi.require_version('GdkPixbuf', '2.0')
from gi.repository import GdkPixbuf
from multiprocessing import Pool
def una(p):
    try: b = GdkPixbuf.Pixbuf.new_from_file_at_size(p, 24, 24); d, r = b.get_pixels(), b.get_rowstride(); return p, sum(d[y * r + x * 4 + 3] > 60 for y in range(b.get_height()) for x in range(b.get_width()))
    except Exception as e: return p, -1
F = [os.path.join(a, f) for a, _, c in os.walk(sys.argv[1]) for f in c if f.endswith('.svg')]
rotti = [f for f in F if not os.path.exists(f)]; veri = [f for f in F if not os.path.islink(f)]
with Pool() as p: r = p.map(una, veri, 40)
male = [x for x in r if x[1] < 40]
print(len(F), 'nomi,', len(veri), 'file,', len(rotti), 'collegamenti spezzati,', sum(n < 0 for _, n in r), 'illeggibili,', len(male), 'quasi vuote'); print(*[f'{n} {os.path.relpath(p, sys.argv[1])}' for p, n in sorted(male, key=lambda x: x[1])[:40]], sep='\n')
