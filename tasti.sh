#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Lo schema dei tasti di Vetro: Ctrl+Alt comanda la scrivania, Super apre soltanto il menu.
# The Vetro key scheme: Ctrl+Alt drives the desktop, Super only opens the menu.
#   vetro-tasti applica    lo mette al posto delle scorciatoie attuali, dopo averne fatto una copia / apply it, after a backup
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
servizio(){ I=${XDG_CONFIG_HOME:-$HOME/.config}/vetro/finestre.ini; [ -e "$I" ] || return 0; sed -i '/^ *\(tasti_misura\|mai_chiudere\) *=/d' "$I"; [ "$1" = no ] || sed -i '0,/^\[finestre\]/s//&\ntasti_misura=si\nmai_chiudere=si/' "$I"; }
togli_blocco(){ [ ! -e "$X" ] || sed -i "/^$INI\$/,/^$FIN\$/d" "$X"; [ -s "$X" ] || rm -f "$X"; }

if [ "${1:-}" = annulla ]; then
  [ -e "$COPIA" ] || { t "Non c'è una copia da rimettere." "There is no backup to put back."; exit 1; }
  ferma; "$S" ripristina "$COPIA"; "$S" salva >/dev/null; togli_blocco; servizio no; rm -f "$COPIA"; riparti; t "Rimesse le scorciatoie di prima." "Previous shortcuts restored."; exit 0
fi
[ "${1:-}" = applica ] || { sed -n '2,5s/^# *//p' "$0"; exit 1; }

ferma
if [ ! -e "$COPIA" ]; then "$S" salva >/dev/null; f=$("$S" copie | head -1); if [ -n "$f" ] && [ -e "$DATI/scorciatoie/copie/$f" ]; then cp "$DATI/scorciatoie/copie/$f" "$COPIA"; else cp "$DATI/scorciatoie/attuali.ini" "$COPIA"; fi; fi

# --- liberare: tutto cio che usa Super, Ctrl+F1..F12, e le combinazioni che cambiano significato ---
C="<Primary><Alt>"; M="<Primary><Shift><Alt>"
xfconf-query -c $CAN -l | grep -E '^/(commands|xfwm4)/custom/' | while read -r p; do
  k=${p#/*/custom/}
  case "$k" in
    *"<Super>"*|"<Primary>F"[0-9]|"<Primary>F1"[0-2]|"$C"KP_*|"$C"Up|"$C"Down|"$C"[0-9]|"$C"[vnaciph]|"<Alt>"KP_*|"<Shift><Alt>"Left|"<Shift><Alt>"Right|"<Shift><Alt>"Up|"<Shift><Alt>"Down|"$M"n|"$M"Up|"$M"Left|"$M"Right) via "$p";;
  esac
done
sleep 1      # chi aveva quei tasti deve prima lasciarli

# --- tastierino: la mappa dello schermo (con e senza BlocNum) ---
n(){ c "${C}KP_$1" "$F $3"; [ "$2" = - ] || c "${C}KP_$2" "$F $3"; }
n 7 Home alto-sinistra;    n 8 Up sopra;            n 9 Page_Up alto-destra
n 4 Left gira-sinistra;    n 5 Begin gira-centro;   n 6 Right gira-destra
n 1 End basso-sinistra;    n 2 Down sotto;          n 3 Next basso-destra
n 0 Insert libera;         n Enter - piena
servizio si      # + e - del tastierino e Ctrl+Alt+Backspace spento: XFCE non puo farlo, ci pensa vetro-finestre
# gli stessi con + e - della tastiera normale (dove + vuole Maiusc, il tasto si chiama come il segno in basso)
piu=$(xmodmap -pke 2>/dev/null | awk '$1=="keycode" && $4=="plus" {print "plus"; exit} $1=="keycode" && $4!="plus" && $5=="plus" {print $4; exit}')
c "${C}${piu:-plus}" "$F allarga"; [ -n "$piu" ] || c "${C}equal" "$F allarga"; c "${C}minus" "$F stringi"
for i in 1 2 3 4 5 6 7 8 9; do w "<Alt>KP_$i" "workspace_${i}_key"; done
# --- frecce: ci si sposta ---
w "${C}Left" left_workspace_key; w "${C}Right" right_workspace_key; w "${C}Down" show_desktop_key; c "${C}Up" "$V --panoramica"
w "${M}Left" move_window_left_workspace_key; w "${M}Right" move_window_right_workspace_key
# senza tastierino: le meta
c "<Shift><Alt>Left" "$F gira-sinistra"; c "<Shift><Alt>Right" "$F gira-destra"; c "<Shift><Alt>Up" "$F sopra"; c "<Shift><Alt>Down" "$F sotto"
# --- lettere: l'iniziale ---
[ "$(xfconf-query -c $CAN -p "/commands/custom/${C}t" 2>/dev/null)" ] || c "${C}t" "exo-open --launch TerminalEmulator"
[ "$(xfconf-query -c $CAN -p "/commands/custom/${C}f" 2>/dev/null)" ] || c "${C}f" thunar
[ "$(xfconf-query -c $CAN -p "/commands/custom/${C}l" 2>/dev/null)" ] || c "${C}l" xflock4
c "${C}v" "$V --appunti"; c "${C}p" "$BIN/vetro-cattura colore"; c "${C}n" "$V --notifiche"; c "${C}c" "$V --controlli"; c "${C}a" "$V --ambienti"; c "${C}i" "$V --preferenze"; c "${C}h" "$V --legenda"
c "${M}n" "$V --non-disturbare"
c "${C}0" "$V --ambiente-base"; for i in 1 2 3 4; do c "${C}$i" "$V --ambiente-$i"; done
# con Maiusc un numero cambia nome a seconda della tastiera: 1 e "exclam", 2 "quotedbl" oppure "at"...
for i in 1 2 3 4; do k=$(xmodmap -pke 2>/dev/null | awk -v c=$((9+i)) '$1=="keycode" && $2==c {print $5}'); c "$M${k:-$i}" "$V --disposizione-$i"; done

"$S" salva >/dev/null; riparti

togli_blocco      # le prime versioni spegnevano li Ctrl+Alt+Backspace, ma XFCE lo riaccendeva
t "Schema dei tasti attivo. Ctrl+Alt+H lo mostra; vetro-tasti annulla rimette quello di prima." "Key scheme active. Ctrl+Alt+H shows it; vetro-tasti annulla puts the previous one back."
