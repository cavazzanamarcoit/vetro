#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Esegue prove/NOME.py in uno Xephyr con sessione, configurazione e dati propri.
# Uso: prove/isola.sh NOME [CARTELLA_FOTO]   (VETRO_SCHERMO=N per scegliere lo schermo)
Q=$(realpath "$(dirname "$0")/.."); O=$(mktemp -d /tmp/vetro-prova.XXXX); F=${2:-$O}; N=${VETRO_SCHERMO:-42}
Xephyr :$N -screen "${VETRO_MISURA:-1280x800}" -ac >/dev/null 2>&1 & X=$!; sleep 1
mkdir -p "$O/c/vetro" "$O/d/themes" "$O/casa" "$O/k"; cp -r "$Q/tema/Vetro" "$O/d/themes/"; [ -d "$HOME/.local/share/icons/Vetro" ] && { mkdir -p "$O/d/icons"; ln -s "$HOME/.local/share/icons/Vetro" "$O/d/icons/Vetro"; }
sed -n '/^"""CONF/,/^"""/{//!p}' "$Q/prove/$1.py" >"$O/c/vetro/pannello.ini"
DISPLAY=:$N XDG_CONFIG_HOME=$O/c XDG_DATA_HOME=$O/d XDG_CACHE_HOME=$O/k VETRO_PLUGIN=$Q/build/plugin GTK_THEME=Vetro GDK_BACKEND=x11 NO_AT_BRIDGE=1 PYTHONPATH=$Q/prove PYTHONDONTWRITEBYTECODE=1 Q=$Q F=$F O=$O \
  timeout "${VETRO_TEMPO:-70}" dbus-run-session -- python3 "$Q/prove/$1.py" 2>"$O/registro"; r=$?
kill $X; [ $r = 124 ] && echo "ERRORE  $1: tempo scaduto"; grep -E 'CRITICAL|WARNING|Traceback|Error|caduto|assert|line [0-9]' "$O/registro" | grep -vE 'dconf|xfconf|xfwm4|a11y|xfsettings|libEGL|MESA|fusermount' | sort | uniq -c | head -15; rm -rf "$O"; exit $r
