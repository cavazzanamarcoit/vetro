#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Prova il guardiano contro i casi di perdita, in cartelle e bus temporanei.
# Le prove sono indipendenti e girano in parallelo.
P=${1:-$(dirname "$0")/../build/vetro-scorciatoie}; P=$(realpath "$P"); export P
W=$(mktemp -d /tmp/vetro-prove.XXXX); export W
export XDG_CONFIG_DIRS=${XDG_CONFIG_DIRS:-/etc/xdg/xdg-xfce:/etc/xdg}
unset DISPLAY DBUS_SESSION_BUS_ADDRESS
cat >"$W/lib.sh" <<'L'
C=xfce4-keyboard-shortcuts; Z='/commands/custom/<Super>z'; F2='/commands/custom/<Alt>F2'
FILE=$XDG_CONFIG_HOME/xfce4/xfconf/xfce-perchannel-xml/$C.xml
ARC=$XDG_DATA_HOME/vetro/scorciatoie/attuali.ini
setk(){ xfconf-query -c $C -p "$1" -n -t string -s "$2"; }
getk(){ timeout 5 xfconf-query -c $C -p "$1" 2>/dev/null; }
togli(){ xfconf-query -c $C -p "$1" -r; }
pidx(){ dbus-send --session --print-reply --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID string:org.xfce.Xfconf | awk '/uint32/{print $2}'; }
base(){ setk "$Z" prova; setk "$F2" mio; xfconf-query -c $C -p /commands/custom/override -n -t bool -s true; for i in 1 2 3 4 5 6; do setk "/commands/custom/<Super>F$i" "cmd$i"; done; }
guardia(){ $P servizio >>$XDG_DATA_HOME.log 2>&1 & G=$!; sleep 1.2; }
esito(){ [ "$2" = "$3" ] && echo "OK      $1" || echo "ERRORE  $1: atteso '$2', trovato '$3'"; }
L
sess(){ local n=$1; mkdir -p "$W/$n/c" "$W/$n/d"; XDG_CONFIG_HOME=$W/$n/c XDG_DATA_HOME=$W/$n/d timeout 40 dbus-run-session -- bash -c ". $W/lib.sh; $2" 2>/dev/null; }

t_kill(){ sess kill 'base; guardia; setk "$Z" cambiata; sleep .8; kill -9 $(pidx); sleep 2
  esito "xfconfd ucciso subito dopo la modifica" "cambiata mio" "$(getk "$Z") $(getk "$F2")"; kill $G'; }
t_file(){ sess file 'base; guardia; sleep 5.5; kill $G'; truncate -s 300 "$W/file/c/xfce4/xfconf/xfce-perchannel-xml/xfce4-keyboard-shortcuts.xml"
  sess file 'guardia; sleep 1; esito "file danneggiato" "prova mio" "$(getk "$Z") $(getk "$F2")"; kill $G'; }
t_due(){ sess due 'base; sleep 5.5'
  ( sess due 'getk "$Z" >/dev/null; guardia; sleep 6; setk /commands/custom/seconda y; sleep 6; kill $G' ) & sleep 2.5
  sess due 'guardia; setk "/commands/custom/<Super>x" prima; sleep 6; kill $G'; wait
  sess due 'guardia; sleep 1; esito "due sessioni insieme" "prima y prova" "$(getk "/commands/custom/<Super>x") $(getk /commands/custom/seconda) $(getk "$Z")"; kill $G'; }
t_over(){ export L=$(ls /usr/lib/*/libxfce4kbd-private-3.so* | head -1)
  sess over 'base; guardia; xfconf-query -c $C -p /commands/custom/override -r
  python3 -c "
import ctypes,os
x=ctypes.CDLL(\"libxfconf-0.so.3\");k=ctypes.CDLL(os.environ[\"L\"]);x.xfconf_init(None);k.xfce_shortcuts_provider_new(b\"commands\")"
  sleep 2; esito "segnaposto override mancante" "prova mio true" "$(getk "$Z") $(getk "$F2") $(getk /commands/custom/override)"; kill $G'; }
t_massa(){ sess massa 'base; guardia; for i in 1 2 3 4 5 6; do togli "/commands/custom/<Super>F$i"; done; sleep 1.5
  esito "sparite in blocco" "cmd1 cmd6" "$(getk "/commands/custom/<Super>F1") $(getk "/commands/custom/<Super>F6")"; kill $G'; }
t_utente(){ sess utente 'base; guardia; togli "$Z"; sleep .8; setk "$F2" nuovo; sleep .8; setk "/commands/custom/<Super>n" aggiunta; sleep .8; kill $G; guardia; sleep 1
  esito "le modifiche volute restano" "|nuovo|aggiunta" "$(getk "$Z")|$(getk "$F2")|$(getk "/commands/custom/<Super>n")"; kill $G'; }
t_copie(){ sess copie 'base; $P salva >/dev/null; N=$($P copie | head -1); sleep 1.1; guardia; setk "$Z" altro; setk /commands/custom/extra e; sleep .8
  $P ripristina $N >/dev/null; sleep 1.2; esito "ritorno a una copia datata" "prova|" "$(getk "$Z")|$(getk /commands/custom/extra)"; kill $G'; }
t_doppi(){ sess doppi 'setk "/xfwm4/custom/<Control><Alt>q" a; setk "/xfwm4/custom/<Primary><Alt>q" a; setk "/xfwm4/custom/<Alt><Control>q" a; setk "/xfwm4/custom/<Control>w" b; setk "/xfwm4/custom/<Primary>w" c
  O=$($P doppioni --togli | tail -1); sleep 6; kill $(pidx); sleep .5
  esito "doppioni tolti, conflitti intatti" "Doppioni tolti: 2, conflitti: 1|a|||b|c" "$O|$(getk "/xfwm4/custom/<Primary><Alt>q")|$(getk "/xfwm4/custom/<Control><Alt>q")|$(getk "/xfwm4/custom/<Alt><Control>q")|$(getk "/xfwm4/custom/<Control>w")|$(getk "/xfwm4/custom/<Primary>w")"'; }

for t in kill file due over massa utente copie doppi; do t_$t >"$W/$t.esito" & done; wait
cat "$W"/*.esito
n=$(cat "$W"/*.esito | grep -c '^OK')
if [ "$n" = 8 ]; then echo "Tutte le 8 prove riuscite"; rm -rf "$W"; else echo "$n su 8 riuscite; registri in $W"; exit 1; fi
