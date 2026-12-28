#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=controlli,notifiche,orologio
"""
from base import *
V = GLib.Variant; NM = 'org.freedesktop.NetworkManager'; NP = '/org/freedesktop/NetworkManager'; log = []
d = S.Popen(['dbus-daemon', '--session', '--nofork', '--print-address=1'], stdout=S.PIPE, text=True); ind = d.stdout.readline().strip(); os.environ['DBUS_SYSTEM_BUS_ADDRESS'] = ind
c = Gio.DBusConnection.new_for_address_sync(ind, Gio.DBusConnectionFlags(1 | 8), None, None); AP = 'org.freedesktop.NetworkManager.AccessPoint'
def ap(n, f, rsn=0, fl=0): return {AP: {'Ssid': V('ay', n.encode()), 'Strength': V('y', f), 'Flags': V('u', fl), 'WpaFlags': V('u', 0), 'RsnFlags': V('u', rsn)}}
rete = {NP: {NM: {'WirelessEnabled': V('b', True), 'WirelessHardwareEnabled': V('b', True)}},
 NP + '/Devices/1': {NM + '.Device': {'DeviceType': V('u', 2), 'State': V('u', 100), 'ActiveConnection': V('o', '/'), 'AvailableConnections': V('ao', [NP + '/Settings/1'])}, NM + '.Device.Wireless': {'ActiveAccessPoint': V('o', NP + '/AccessPoint/1'), 'AccessPoints': V('ao', [NP + '/AccessPoint/%d' % i for i in range(1, 7)])}},
 NP + '/AccessPoint/1': ap('Casa', 80, 0x100, 1), NP + '/AccessPoint/2': ap('Casa', 95, 0x100, 1), NP + '/AccessPoint/3': ap('Vicini', 60, 0x100, 1), NP + '/AccessPoint/4': ap('Bar', 30), NP + '/AccessPoint/5': ap('', 90), NP + '/AccessPoint/6': ap('Moderna', 20, 0x400, 1)}
AD = '/org/bluez/hci0'; blu = {AD: {'org.bluez.Adapter1': {'Powered': V('b', True)}}, AD + '/dev_1': {'org.bluez.Device1': {'Alias': V('s', 'Cuffie'), 'Icon': V('s', 'audio-headphones'), 'Paired': V('b', True), 'Connected': V('b', True)}, 'org.bluez.Battery1': {'Percentage': V('y', 70)}}, AD + '/dev_2': {'org.bluez.Device1': {'Alias': V('s', 'Mouse'), 'Icon': V('s', 'input-mouse'), 'Paired': V('b', True), 'Connected': V('b', False)}}, AD + '/dev_3': {'org.bluez.Device1': {'Alias': V('s', 'Estraneo'), 'Paired': V('b', False), 'Connected': V('b', False)}}}
def reg(p, xml, f): c.register_object(p, Gio.DBusNodeInfo.new_for_xml('<node>' + xml + '</node>').interfaces[0], f, None, None)
def OM(p, dati): reg(p, '<interface name="org.freedesktop.DBus.ObjectManager"><method name="GetManagedObjects"><arg type="a{oa{sa{sv}}}" direction="out"/></method></interface>', lambda q, a, o, i, m, pr, inv: inv.return_value(V('(a{oa{sa{sv}}})', (dati,))))
def prop(p, dati):
    def f(q, a, o, i, m, pr, inv): g, k, v = pr.unpack(); log.append(('Set', k, v)); dati[p][g][k] = V('b', v); inv.return_value(None)
    try: reg(p, '<interface name="org.freedesktop.DBus.Properties"><method name="Set"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="in"/></method></interface>', f)
    except GLib.Error as e: print('proprietà', e)
def met(p, nome, *ms):
    def f(q, a, o, i, m, pr, inv):
        log.append((m, *pr.unpack())); inv.return_value(V('(a{sa{sv}})', ({'802-11-wireless': {'ssid': V('ay', b'Casa')}},)) if m == 'GetSettings' else V('(o)', ('/x',)) if m == 'ActivateConnection' else V('(oo)', ('/x', '/y')) if m == 'AddAndActivateConnection' else None)
    reg(p, f'<interface name="{nome}">' + ''.join(f'<method name="{n}">' + ''.join(f'<arg type="{t}" direction="in"/>' for t in i) + ''.join(f'<arg type="{t}" direction="out"/>' for t in o) + '</method>' for n, i, o in ms) + '</interface>', f)
OM('/org/freedesktop', rete); OM('/', blu); prop(NP, rete); prop(AD, blu)
met(NP, NM, ('ActivateConnection', ['o'] * 3, ['o']), ('AddAndActivateConnection', ['a{sa{sv}}', 'o', 'o'], ['o', 'o'])); met(NP + '/Settings/1', NM + '.Settings.Connection', ('GetSettings', [], ['a{sa{sv}}'])); met(NP + '/Devices/1', NM + '.Device.Wireless', ('RequestScan', ['a{sv}'], [])); met('/x', NM + '.Settings.Connection', ('Delete', [], []))
for i in (1, 2): met(f'{AD}/dev_{i}', 'org.bluez.Device1', ('Connect', [], []), ('Disconnect', [], []))
met('/org/freedesktop/login1/session/auto', 'org.freedesktop.login1.Session', ('SetBrightness', ['s', 's', 'u'], []))
for n in (NM, 'org.bluez', 'org.freedesktop.login1'): Gio.bus_own_name_on_connection(c, n, 0, None, None)
# audio e luminosita finti
os.makedirs(O + '/luci/intel_backlight'); open(O + '/luci/intel_backlight/max_brightness', 'w').write('1000'); open(O + '/luci/intel_backlight/brightness', 'w').write('400'); os.environ['VETRO_LUCI'] = O + '/luci'
os.makedirs(O + '/bin'); open(O + '/bin/pactl', 'w').write('''#!/bin/sh
D=''' + O + '''; case "$1" in get-default-sink) cat $D/def;; list) [ "$2" = short ] && exit; m=$(cat $D/muto); v=$(cat $D/v); for n in uno due; do printf 'Sink #1\\n\\tName: %s\\n\\tDescription: Uscita %s (%s)\\n\\tMute: %s\\n\\tVolume: front-left: 1 / %s%% / -1 dB\\n' $n $n "$n:x" $m $v; done;;
set-default-sink) echo $2 >$D/def;; set-sink-mute) [ $(cat $D/muto) = yes ] && echo no >$D/muto || echo yes >$D/muto;; set-sink-volume) echo ${3%\\%} >$D/v;; esac; echo "$*" >>$D/pactl.log
'''); os.chmod(O + '/bin/pactl', 0o755); os.environ['PATH'] = O + '/bin:' + os.environ['PATH']
for n, v in (('def', 'uno'), ('muto', 'no'), ('v', '55')): open(f'{O}/{n}', 'w').write(v + '\n')
leggi = lambda n: open(f'{O}/{n}').read().strip()
wm = S.Popen(['xfwm4']); dormi(1); p = pannello(); az('controlli', .7); foto('tutto'); g = geo(fogli()[0]); esito('il foglio si apre', True, g[2] >= 356)
X, Y = g[0] + 12, g[1] + 12; L = g[2] - 24
clic(X + 60, Y + 25, d=.4); esito('Wi-Fi: si spegne', [('Set', 'WirelessEnabled', False)], log); dormi(1.6); foto('spento'); log.clear(); clic(X + 60, Y + 25, d=.4); esito('Wi-Fi: si accende', [('Set', 'WirelessEnabled', True)], log); dormi(1.6); log.clear()
clic(X + L / 2 - 22, Y + 25, d=.6); foto('reti'); esito('Wi-Fi: cerca le reti', [('RequestScan', {})], log); log.clear(); h = geo(fogli()[0]); X2, Y2 = h[0] + 12, h[1] + 12
def riga(n): return Y2 + 50 + n * 33
clic(X2 + 80, riga(0), d=.5); esito('rete conosciuta: usa quella salvata', ('ActivateConnection', NP + '/Settings/1', NP + '/Devices/1', NP + '/AccessPoint/1'), log[-1] if log else None); log.clear()
clic(X2 + 80, riga(1), d=.6); foto('parola'); x('type', 'corta'); x('key', 'Return'); esito('parola troppo corta: non parte', 0, len([l for l in log if 'Activate' in l[0]])); x('key', 'ctrl+a'); x('type', 'segretissima'); x('key', 'Return', d=.5); l = [q for q in log if q[0] == 'AddAndActivateConnection']; esito('rete nuova con parola chiave', {'802-11-wireless-security': {'key-mgmt': 'wpa-psk', 'psk': 'segretissima'}}, l[-1][1] if l else None); log.clear()
dormi(.5); foto('dopo'); log.clear(); rete[NP + '/Devices/1'][NM + '.Device']['State'] = V('u', 120); dormi(1.8); foto('sbagliata'); esito('parola sbagliata: la rete appena creata si toglie', [('Delete',)], log); rete[NP + '/Devices/1'][NM + '.Device']['State'] = V('u', 100); dormi(1.8); log.clear(); h = geo(fogli()[0]); X2, Y2 = h[0] + 12, h[1] + 12; clic(X2 + 80, riga(2), d=.6); esito('rete aperta: si collega subito', ('AddAndActivateConnection', {}, NP + '/Devices/1', NP + '/AccessPoint/4'), log[-1] if log else None); log.clear(); h = geo(fogli()[0]); clic(h[0] + 27, h[1] + 26, d=.4)
clic(X + L - 22, Y + 25, d=.6); foto('bluetooth'); h = geo(fogli()[0]); X2, Y2 = h[0] + 12, h[1] + 12; clic(X2 + 80, riga(0), d=.4); h = geo(fogli()[0]); Y2 = h[1] + 12; clic(X2 + 80, riga(1), d=.4); esito('Bluetooth: scollega e collega', [('Disconnect',), ('Connect',)], log); log.clear(); h = geo(fogli()[0]); clic(h[0] + 27, h[1] + 26, d=.5)
g = geo(fogli()[0]); X, Y = g[0] + 12, g[1] + 12; clic(X + 60, Y + 25 + 62, d=.8); foto('luce'); esito('luce notturna accesa', True, 'luce=1' in open(O + '/d/vetro/stato.ini').read()); clic(X + L * .7, Y + 25 + 62, d=.4); esito('Non disturbare acceso', True, 'silenzio=1' in open(O + '/d/vetro/stato.ini').read()); az('luce-notturna'); az('non-disturbare'); esito('e spenti dalle scorciatoie', True, 'luce=0' in open(O + '/d/vetro/stato.ini').read() and 'silenzio=0' in open(O + '/d/vetro/stato.ini').read())
yv = Y + 2 * 56 + 8 + 10 + 17; clic(X + 17, yv, d=.5); esito('muto', 'yes', leggi('muto')); foto('muto'); clic(X + 17, yv, d=.5); clic(X + L * .8, yv, d=.5); esito('volume', True, 65 < int(leggi('v')) < 90)
clic(X + L / 2, yv + 42, d=.6); foto('uscite'); h = geo(fogli()[0]); clic(h[0] + 90, h[1] + 12 + 50 + 33, d=.7); foto('uscita2'); esito('uscita audio', 'due', leggi('def')); h = geo(fogli()[0]); clic(h[0] + 27, h[1] + 26, d=.4); log.clear(); clic(X + L * .6, yv + 83, d=.5); foto('fine'); l = [q for q in log if q[0] == 'SetBrightness']; esito('luminosità', ('backlight', 'intel_backlight', True), (l[-1][1], l[-1][2], 450 < l[-1][3] < 700) if l else None)
x('key', 'Escape'); esito('si chiude', 0, len(fogli())); log.clear(); open(O + '/pactl.log', 'w').close(); dormi(3); esito('da chiuso non interroga nessuno', ('', []), (leggi('pactl.log'), log)); esito('il pannello non è mai caduto', None, p.poll()); d.terminate(); dormi(.3); az('controlli', .6); foto('senza'); esito('senza servizi di sistema: vivo', None, p.poll()); fine(p, wm)
