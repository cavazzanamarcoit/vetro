#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=menu
fine=rotto,orologio
"""
from base import *
import shutil
PL = O + '/plugin'; shutil.copytree(Q + '/build/plugin', PL); os.environ['VETRO_PLUGIN'] = PL; C = O + '/r.c'
open(C, 'w').write('#include "vetro-plugin.h"\n#include <signal.h>\n#include <stdlib.h>\nstatic gboolean ora(gpointer x) { (void)x; const char *e = g_getenv("SANO"); if (!e) { *(volatile int *)0 = 1; } return FALSE; }\nGtkWidget *vetro_crea(VetroContesto *c) { (void)c; g_timeout_add(150, ora, NULL); return gtk_label_new("ROTTO"); }\n')
def compila(src, nome): f = S.run('pkg-config --cflags --libs gtk+-3.0 gmodule-export-2.0', shell=True, capture_output=True, text=True).stdout.split(); S.run(['gcc', '-fPIC', '-shared', '-I' + Q + '/src', src, '-o', f'{PL}/{nome}.so', *f], check=True)
compila(C, 'rotto'); L = open(O + '/log', 'w+')
def avvia(): L.seek(0); L.truncate(); return S.Popen([P], stderr=L)
def log(): return open(O + '/log').read()
def bar(): return finestre('^vetro-pannello$')
p = avvia(); attendi(lambda: 'senza il plugin rotto' in log(), 8); attendi(bar, 4); dormi(1.2); esito('dopo tre cadute toglie il colpevole', (3, True), (log().count('caduto (segnale 11, plugin rotto)'), bool(bar()))); n = log().count('caduto'); dormi(1.5); esito('e resta in piedi', n, log().count('caduto')); foto('escluso'); r = S.run([P, '--menu'], capture_output=True).returncode; dormi(.4); esito('il resto funziona', (0, True), (r, bool(fogli()))); x('key', 'Escape'); az('emergenza', .5); foto('spiega'); f = geo(fogli()[0]); x('key', 'Escape')
ini('fine=rotto,orologio', 'fine=orologio'); dormi(1); esito('corretto il file riparte da solo', (True, 1), (bool(bar()), S.run([P, '--emergenza'], capture_output=True).returncode)); p.terminate(); p.wait(5)
# un guasto senza colpevole riconoscibile: il plugin manda il segnale da un programma esterno
open(C, 'w').write('#include "vetro-plugin.h"\n#include <unistd.h>\nstatic gboolean ora(gpointer x) { (void)x; char c[64]; g_snprintf(c, 64, "kill -SEGV %d", getpid()); g_spawn_command_line_async(c, NULL); return FALSE; }\nGtkWidget *vetro_crea(VetroContesto *c) { (void)c; g_timeout_add(150, ora, NULL); return gtk_label_new("ROTTO"); }\n'); compila(C, 'rotto'); t = open(INI).read(); open(INI, 'w').write(t.replace('fine=orologio', 'fine=rotto,orologio')); p = avvia(); attendi(lambda: 'emergenza (1)' in log(), 9); attendi(bar, 4); dormi(1); foto('essenziale'); esito('pannello essenziale', (True, 0), (bool(bar()), S.run([P, '--menu'], capture_output=True).returncode)); esito('configurazione intatta', True, 'rotto' in open(INI).read()); x('key', 'Escape'); p.terminate(); p.wait(5)
compila(C, 'menu'); p = avvia(); attendi(lambda: 'emergenza (2)' in log(), 14); attendi(bar, 4); dormi(1); foto('nudo'); esito('ultima spiaggia: nessun plugin', (True, 0), (bool(bar()), S.run([P, '--emergenza'], capture_output=True).returncode)); p.terminate(); p.wait(5); esito('si chiude quando glielo si chiede', True, p.returncode is not None); fine()
