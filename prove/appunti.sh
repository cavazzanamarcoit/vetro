#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Prova la cronologia degli appunti in uno Xephyr con sessione, configurazione e appunti propri.
# Uso: prove/appunti.sh [CARTELLA_FOTO] (serve una sessione grafica per aprire Xephyr)
Q=$(realpath "$(dirname "$0")/.."); O=$(mktemp -d /tmp/vetro-appunti.XXXX); F=${1:-$O}; N=${VETRO_SCHERMO:-31}
Xephyr :$N -screen 1280x800 -ac >/dev/null 2>&1 & X=$!; sleep 1
mkdir -p "$O/c/vetro" "$O/d" "$O/h"; printf '[barra:principale]\nposizione=basso\nfine=appunti,orologio\n[appunti]\nquante=8\nricorda=si\n' >"$O/c/vetro/pannello.ini"
mkdir "$O/temi"; cp -r "$Q/tema/Vetro" "$O/temi/"; mkdir "$O/d/themes"; ln -s "$O/temi/Vetro" "$O/d/themes/Vetro"
DISPLAY=:$N XDG_CONFIG_HOME=$O/c XDG_DATA_HOME=$O/d VETRO_PLUGIN=$Q/build/plugin GTK_THEME=Vetro GDK_BACKEND=x11 NO_AT_BRIDGE=1 Q=$Q F=$F timeout 70 dbus-run-session -- python3 "$Q/prove/appunti.py" 2>"$O/registro"; r=$?
kill $X; grep -vE '^$|dbus|xfconf|xfwm4|dconf' "$O/registro" | head -20; rm -rf "$O"; exit $r
