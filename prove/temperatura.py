#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
inizio=finestre
fine=sistema,temperatura | orologio
[temperatura]
ogni=1
"""
from base import *
import shutil, threading
R = O + '/sys'; H = R + '/class/hwmon'; os.environ['VETRO_SYS'] = R
def scrivi(f, t): os.makedirs(os.path.dirname(f), exist_ok=True); open(f, 'w').write(str(t) + '\n')
def sensore(i, nome, **v):
    scrivi(f'{H}/hwmon{i}/name', nome)
    for k, x_ in v.items(): scrivi(f'{H}/hwmon{i}/' + k.replace('__', '/'), x_)
# una libreria NVIDIA finta: 71 gradi, conta quante volte viene aperta
open(O + '/nv.c', 'w').write('#include <stdio.h>\nstatic void n(char c){FILE*f=fopen("%s/nv.log","a");fputc(c,f);fclose(f);}\nint nvmlInit_v2(void){n(\'a\');return 0;}int nvmlShutdown(void){n(\'c\');return 0;}int nvmlDeviceGetCount_v2(unsigned*x){*x=1;return 0;}int nvmlDeviceGetHandleByIndex_v2(unsigned i,void**h){*h=(void*)1;return 0;}int nvmlDeviceGetName(void*h,char*s,unsigned l){snprintf(s,l,"Finta RTX");return 0;}int nvmlDeviceGetTemperature(void*h,int k,unsigned*t){n(\'l\');*t=71;return 0;}\n' % O)
S.run(['gcc', '-shared', '-fPIC', '-o', O + '/libnvidia-ml.so.1', O + '/nv.c'], check=True); os.environ['LD_LIBRARY_PATH'] = O
def log(): return open(O + '/nv.log').read() if os.path.exists(O + '/nv.log') else ''
def largo(): return geo(finestre('^vetro-pannello$')[0])
def righe():      # il suggerimento dice tutti i valori
    x('mousemove', 640, 300, d=.2); px = 1280 - 150; x('mousemove', px, 775, d=.1); x('mousemove', px + 3, 776, d=1); foto('sugg')
os.makedirs(H); p = pannello(); foto('nessuno')
def ritaglio(n): foto(n); return S.run(['sh', '-c', f"python3 -c \"import gi;gi.require_version('GdkPixbuf','2.0');from gi.repository import GdkPixbuf as G;p=G.Pixbuf.new_from_file('{F}/{n}.png').new_subpixbuf(880,754,400,46);print(hash(p.get_pixels()))\""], capture_output=True, text=True, env=dict(os.environ, PYTHONHASHSEED='0')).stdout
a = ritaglio('vuoto'); sensore(0, 'coretemp', temp1_label='Package id 0', temp1_input=47000, temp2_label='Core 0', temp2_input=52000); sensore(1, 'nvme', temp1_input=39000); dormi(2.2); b = ritaglio('cpu'); esito('compare la CPU', True, a != b)
sensore(2, 'amdgpu', temp1_input=61000, device__mem_info_vram_total=8 << 30, device__power__runtime_status='active'); sensore(3, 'amdgpu', temp1_input=44000, device__mem_info_vram_total=512 << 20); dormi(2.2); c = ritaglio('cpu-amd'); esito('compare la GPU', True, b != c)
scrivi(f'{H}/hwmon0/temp1_input', 81000); scrivi(f'{H}/hwmon2/temp1_input', 93000); dormi(2.2); d = ritaglio('caldi'); esito('cambia con il calore', True, c != d); righe()
scrivi(f'{H}/hwmon2/device/power/runtime_status', 'suspended'); dormi(2.2); ritaglio('riposo')
N = R + '/bus/pci/drivers/nvidia/0000:01:00.0/power'; scrivi(N + '/control', 'on'); scrivi(N + '/runtime_status', 'active'); dormi(3.5); ritaglio('nvidia'); g = log(); esito('NVIDIA: aperta una volta, letta piu volte', (1, True, 0), (g.count('a'), g.count('l') >= 2, g.count('c')))
scrivi(N + '/control', 'auto'); dormi(1.5); n0 = len(log()); dormi(4); g = log(); esito('su un portatile si chiude e la lascia riposare', (True, n0), (g.endswith('c'), len(g))); ini('ogni=1', 'ogni=1\nmostra=grafica\nnomi=no\ngradi=fahrenheit'); dormi(.5); scrivi(N + '/runtime_status', 'suspended'); n0 = len(log()); ini('ogni=1', 'ogni=2'); dormi(2.5); esito('spenta: non la sveglia', n0, len(log())); ritaglio('fahrenheit')
shutil.rmtree(H); shutil.rmtree(R + '/bus'); scrivi(R + '/class/thermal/thermal_zone0/type', 'x86_pkg_temp'); scrivi(R + '/class/thermal/thermal_zone0/temp', 55000); ini('mostra=grafica', 'mostra=entrambi'); dormi(1); ritaglio('zone')
for i in range(6): ini('ogni=2', 'ogni=3') if i % 2 == 0 else ini('ogni=3', 'ogni=2')      # ricariche con letture in corso
esito('mai caduto', None, p.poll()); fine(p)
