#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Prova il menu in una sessione isolata: righe complete dopo l'apertura, tasti, ricerca, categorie. Uso: prove/menu.sh [FOTO.png]
Q=$(realpath "$(dirname "$0")/.."); O=$(mktemp -d); N=${VETRO_SCHERMO:-37}; Xephyr :$N -screen 1280x800 -ac >/dev/null 2>&1 & X=$!; sleep 1
mkdir -p "$O/vetro" "$O/d/themes" "$O/d/applications" "$O/f"; printf '#!/bin/sh\ntouch %s/avviataI\n' "$O" >"$O/f/xfce4-settings-manager"; chmod +x "$O/f/xfce4-settings-manager"; cp -r "$Q/tema/Vetro" "$O/d/themes/"; printf '[barra:principale]\ncentro=menu\n' >"$O/vetro/pannello.ini"
for i in A Z; do printf '[Desktop Entry]\nType=Application\nName=%s\nCategories=Game;\nExec=touch %s\n' "$([ $i = A ] && echo 000Prova || echo zzzUltima)" "$O/avviata$i" >"$O/d/applications/prova$i.desktop"; done
cat >"$O/s.sh" <<P
esito(){ [ "\$2" = "\$3" ] && echo "OK      \$1" || { echo "ERRORE  \$1: atteso \$2, trovato \$3"; touch $O/male; }; }
c(){ [ -e $O/avviata\$1 ] && echo si || echo no; rm -f $O/avviata\$1; }; m(){ $Q/build/vetro-pannello --menu; sleep \${1:-.3}; }
xfwm4 & W=\$!; sleep 1; $Q/build/vetro-pannello & P=\$!; sleep 3
m; xdotool key Return; sleep .4; esito "Invio apre la prima riga" si \$(c A)
m; xdotool key Tab; sleep .5; [ -n "$1" ] && xfce4-screenshooter -f -s "$1"; xdotool key shift+Tab shift+Tab Tab; sleep .2; xdotool key --delay 4 --repeat 250 Down; sleep .4; xdotool key Return; sleep .4; esito "con le frecce si arriva all'ultima" si \$(c Z)
m .02; xdotool type --delay 5 zzzult; sleep .3; xdotool key Return; sleep .4; esito "ricerca appena aperto" si \$(c Z)
m .02; m .02; m; xdotool type --delay 5 000prova; sleep .3; xdotool key Return; sleep .4; esito "aperto, chiuso e riaperto di fretta" si \$(c A)
xdotool mousemove 640 777; xdotool mousedown 1; sleep .3; esito "si apre alla pressione" 1 \$(xdotool search --onlyvisible --name '^Vetro$' | wc -l); xdotool mouseup 1; sleep .3; esito "e resta aperto al rilascio" 1 \$(xdotool search --onlyvisible --name '^Vetro$' | wc -l)
xdotool click 1; sleep .3; esito "secondo clic lo chiude" 0 \$(xdotool search --onlyvisible --name '^Vetro$' | wc -l)
m; eval "\$(xdotool getwindowgeometry --shell \$(xdotool search --onlyvisible --name '^Vetro$'))"; xdotool mousemove \$((X+WIDTH-32)) \$((Y+32)); sleep .2; xdotool click 1; sleep .5; esito "il pulsante apre il Gestore delle impostazioni" si \$(c I); esito "e il menu si chiude" 0 \$(xdotool search --onlyvisible --name '^Vetro$' | wc -l)
esito "nessuna caduta" si \$(kill -0 \$P && echo si); kill \$P \$W
P
PATH=$O/f:$PATH DISPLAY=:$N XDG_CONFIG_HOME=$O XDG_DATA_HOME=$O/d VETRO_PLUGIN=$Q/build/plugin GTK_THEME=Vetro NO_AT_BRIDGE=1 timeout 50 dbus-run-session -- bash "$O/s.sh" 2>"$O/reg"; grep -iE 'critical|caduto|vetro-pannello.*warn' "$O/reg"
kill $X; [ -e "$O/male" ] && r=1 || r=0; rm -rf "$O"; exit $r
