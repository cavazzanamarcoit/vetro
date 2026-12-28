#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Lo schema dei tasti di Vetro: Ctrl+Alt comanda la scrivania, Super apre soltanto il menu.
# The Vetro key scheme: Ctrl+Alt drives the desktop, Super only opens the menu.
#   vetro-tasti applica    toglie tutte le scorciatoie attuali, dopo averne fatto una copia, e lo mette / back up and remove all current shortcuts, then apply it
#   vetro-tasti annulla    rimette quelle di prima / undo: put the previous shortcuts back
set -eu
# lingua dei messaggi: italiano se il sistema e in italiano, altrimenti inglese (VETRO_LINGUA=it|en prevale)
_l=${VETRO_LINGUA:-${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}}; case "$_l" in ""|C|POSIX) ;; *) [ -n "${VETRO_LINGUA:-}" ] || _l=${LANGUAGE:-$_l};; esac
case "$_l" in it|it[_.@:-]*) IT=1;; *) IT=;; esac
t(){ if [ -n "$IT" ]; then echo "$1"; else echo "$2"; fi; }
BIN=$HOME/.local/bin; DATI=${XDG_DATA_HOME:-$HOME/.local/share}/vetro; COPIA=$DATI/scorciatoie/prima-dello-schema.ini
CAN=xfce4-keyboard-shortcuts; F=$BIN/vetro-finestre; V=$BIN/vetro-pannello; S=$BIN/vetro-scorciatoie
xfconf-query -l >/dev/null || { t "Esegui questo script dentro la sessione XFCE." "Run this script inside the XFCE session."; exit 1; }
ferma(){ [ -z "${VETRO_PROVA:-}" ] || return 0; pkill -u "$(id -u)" -x vetro-scorciato 2>/dev/null || true; sleep .3; }      # il custode scambierebbe un cambio cosi grande per una perdita
riparti(){ [ -z "${VETRO_PROVA:-}" ] || return 0; setsid "$S" servizio >"$DATI/vetro-scorciatoie.log" 2>&1 </dev/null & }
c(){ xfconf-query -c $CAN -p "/commands/custom/$1" -n -t string -s "$2"; }
w(){ xfconf-query -c $CAN -p "/xfwm4/custom/$1" -n -t string -s "$2"; }
via(){ xfconf-query -c $CAN -p "$1" -r 2>/dev/null || true; }
X=$HOME/.xprofile; INI='# >>> vetro-tasti'; FIN='# <<< vetro-tasti'
# $1: "togli" oppure si/no per + e - del tastierino
servizio(){ I=${XDG_CONFIG_HOME:-$HOME/.config}/vetro/finestre.ini; [ -e "$I" ] || return 0; sed -i '/^ *\(tasti_misura\|mai_chiudere\) *=/d' "$I"; [ "$1" = togli ] || sed -i "0,/^\[finestre\]/s//&\ntasti_misura=$1\nmai_chiudere=si/" "$I"; }
togli_blocco(){ [ ! -e "$X" ] || sed -i "/^$INI\$/,/^$FIN\$/d" "$X"; [ -s "$X" ] || rm -f "$X"; }

if [ "${1:-}" = annulla ]; then
  [ -e "$COPIA" ] || { t "Non c'è una copia da rimettere." "There is no backup to put back."; exit 1; }
  ferma; "$S" ripristina "$COPIA"; "$S" salva >/dev/null; togli_blocco; servizio togli; rm -f "$COPIA"; riparti; t "Rimesse le scorciatoie di prima." "Previous shortcuts restored."; exit 0
fi
[ "${1:-}" = applica ] || { sed -n '2,5s/^# *//p' "$0"; exit 1; }

ferma
"$S" salva >/dev/null      # una copia datata di com'erano adesso, anche se lo schema c'era gia
if [ ! -e "$COPIA" ]; then f=$("$S" copie | head -1); if [ -n "$f" ] && [ -e "$DATI/scorciatoie/copie/$f" ]; then cp "$DATI/scorciatoie/copie/$f" "$COPIA"; else cp "$DATI/scorciatoie/attuali.ini" "$COPIA"; fi; fi

# --- com'e fatta la macchina ---
# UN SOLO TASTO PER AZIONE: il gestore delle finestre di XFCE ne ascolta uno, e fra due quale vince e un caso.
# Portatili (spesso senza tastierino): le meta vanno sulle frecce. Macchine virtuali: + e - del tastierino spesso li tiene il computer ospite.
TASTIERINO=si; case "$(cat /sys/class/dmi/id/chassis_type 2>/dev/null)" in 8|9|10|14|30|31|32) TASTIERINO=no;; esac
case "${VETRO_TASTIERINO:-}" in si|no) TASTIERINO=$VETRO_TASTIERINO;; esac
MISURA=$TASTIERINO; [ -n "${VETRO_TASTIERINO:-}" ] || ! grep -qw hypervisor /proc/cpuinfo 2>/dev/null || MISURA=no

# --- via tutte quelle di prima; di loro si tengono i comandi di terminale, file e blocco, e i tasti speciali non usati da Vetro ---
era(){ xfconf-query -c $CAN -p "/commands/custom/$1" 2>/dev/null || true; }
C="<Primary><Alt>"; M="<Primary><Shift><Alt>"
term=$(era "${C}t"); file=$(era "${C}f"); blocco=$(era "${C}l")
speciali=(); while read -r p; do [ -n "$p" ] || continue; v=$(era "${p##*/}"); [ -z "$v" ] || speciali+=("${p##*/}" "$v"); done < <(xfconf-query -c $CAN -l | grep -E '^/commands/custom/XF86[A-Za-z0-9]+$' || true)
xfconf-query -c $CAN -l | grep -E '^/(commands|xfwm4)/custom/' | grep -vE '/custom/override$' | while read -r p; do via "$p"; done
for g in commands xfwm4; do xfconf-query -c $CAN -p /$g/custom/override -n -t bool -s true; done      # senza, XFCE rimetterebbe le sue
sleep 1      # chi aveva quei tasti deve prima lasciarli

# --- finestre: un tasto ciascuna ---
w "<Alt>minus" close_window_key
w "<Alt>F6" stick_window_key; w "<Alt>F7" move_window_key; w "<Alt>F8" resize_window_key; w "<Alt>F9" hide_window_key; w "<Alt>F10" maximize_window_key; w "<Alt>F11" fullscreen_key; w "<Alt>F12" above_key; w "<Shift><Alt>Page_Up" raise_window_key; w "<Shift><Alt>Page_Down" lower_window_key; w "<Alt>space" popup_menu_key
w Escape cancel_key; w Up up_key; w Down down_key; w Left left_key; w Right right_key      # servono mentre si sposta o ridimensiona con le frecce
c "<Alt>Tab" "$V --finestra-dopo"; c "<Shift><Alt>ISO_Left_Tab" "$V --finestra-prima"      # con Maiusc il tasto Tab si chiama cosi

# --- tastierino: la mappa dello schermo. Ogni tasto ha due nomi, con e senza BlocNum: e lo stesso tasto, e servono entrambi ---
n(){ c "${C}KP_$1" "$F $3"; [ "$2" = - ] || c "${C}KP_$2" "$F $3"; }
n 7 Home alto-sinistra;                                                  n 9 Page_Up alto-destra
n 5 Begin gira-centro; n 1 End basso-sinistra; n 3 Next basso-destra; n 0 Insert libera; n Enter - piena
if [ $TASTIERINO = si ]; then n 4 Left gira-sinistra; n 6 Right gira-destra; n 8 Up sopra; n 2 Down sotto
else c "<Shift><Alt>Left" "$F gira-sinistra"; c "<Shift><Alt>Right" "$F gira-destra"; c "<Shift><Alt>Up" "$F sopra"; c "<Shift><Alt>Down" "$F sotto"; fi
servizio $MISURA      # + e - del tastierino e Ctrl+Alt+Backspace spento: XFCE non puo farlo, ci pensa vetro-finestre
if [ $MISURA = no ]; then      # + e - della tastiera normale (dove + vuole Maiusc, il tasto si chiama come il segno in basso)
  piu=$(xmodmap -pke 2>/dev/null | awk '$1=="keycode" && $4=="plus" {print "plus"; exit} $1=="keycode" && $4!="plus" && $5=="plus" {print $4; exit}')
  c "${C}${piu:-equal}" "$F allarga"; c "${C}minus" "$F stringi"
fi
# --- spazi di lavoro: Ctrl+numero, tanti quanti sono (almeno quattro) ---
spazi=$(xfconf-query -c xfwm4 -p /general/workspace_count 2>/dev/null || echo 4); [ "$spazi" -ge 4 ] 2>/dev/null || spazi=4; [ "$spazi" -le 9 ] || spazi=9
for i in $(seq "$spazi"); do w "<Primary>$i" "workspace_${i}_key"; done
w "${C}Left" left_workspace_key; w "${C}Right" right_workspace_key; w "${C}Down" show_desktop_key; c "${C}Up" "$V --panoramica"
w "${M}Left" move_window_left_workspace_key; w "${M}Right" move_window_right_workspace_key
w "<Alt>Insert" add_workspace_key; w "<Alt>Delete" del_workspace_key
# --- lettere: l'iniziale ---
c "${C}t" "${term:-exo-open --launch TerminalEmulator}"; c "${C}f" "${file:-thunar}"; c "${C}l" "${blocco:-xflock4}"
c "${C}v" "$V --appunti"; c "${C}p" "$BIN/vetro-cattura colore"; c "${C}n" "$V --notifiche"; c "${C}c" "$V --controlli"; c "${C}a" "$V --ambienti"; c "${C}i" "$V --preferenze"; c "${C}h" "$V --legenda"
c "${M}n" "$V --non-disturbare"
c "${C}0" "$V --ambiente-base"; for i in 1 2 3 4; do c "${C}$i" "$V --ambiente-$i"; done
# con Maiusc un numero cambia nome a seconda della tastiera: 1 e "exclam", 2 "quotedbl" oppure "at"...
for i in 1 2 3 4; do k=$(xmodmap -pke 2>/dev/null | awk -v c=$((9+i)) '$1=="keycode" && $2==c {print $5}'); c "$M${k:-$i}" "$V --disposizione-$i"; done
# --- programmi e sessione ---
c "<Alt>F2" "xfce4-appfinder --collapsed"; c "<Alt>F3" xfce4-appfinder; c "<Primary><Shift>Escape" xfce4-taskmanager; c "${C}Escape" xkill; c "${C}Delete" xfce4-session-logout
c Print "$BIN/vetro-cattura"; c "<Alt>Print" "$BIN/vetro-cattura finestra"; c "<Shift>Print" "$BIN/vetro-cattura schermo"
# --- tasti speciali ---
c XF86AudioRaiseVolume "$V --volume-su"; c XF86AudioLowerVolume "$V --volume-giu"; c XF86AudioMute "$V --volume-muto"
c XF86AudioPlay "$V --musica-pausa"; c XF86AudioNext "$V --musica-avanti"; c XF86AudioPrev "$V --musica-indietro"
if [ -n "$(ls -A /sys/class/backlight 2>/dev/null)" ]; then c XF86MonBrightnessUp "$V --luminosita-su"; c XF86MonBrightnessDown "$V --luminosita-giu"; fi
i=0; while [ $i -lt ${#speciali[@]} ]; do      # il tasto della posta, della calcolatrice...: se liberi, e se nessun altro fa gia la stessa cosa
  k=${speciali[$i]}; v=${speciali[$((i+1))]}; i=$((i+2)); [ -z "$(era "$k")" ] || continue
  xfconf-query -c $CAN -lv | grep '^/commands/custom/' | sed -E 's/^[^ ]+ +//' | grep -qxF -- "$v" || c "$k" "$v"
done

"$S" salva >/dev/null; riparti

togli_blocco      # le prime versioni spegnevano li Ctrl+Alt+Backspace, ma XFCE lo riaccendeva
t "Scorciatoie di prima tolte (ne resta una copia) e schema dei tasti attivo. Ctrl+Alt+H lo mostra; vetro-tasti annulla rimette quelle di prima." "Previous shortcuts removed (a backup is kept) and key scheme active. Ctrl+Alt+H shows it; vetro-tasti annulla puts the previous ones back."
