#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Riporta XFCE com'era prima di Vetro. Le configurazioni in ~/.config/vetro restano.
# Puts XFCE back as it was before Vetro. Your settings in ~/.config/vetro are kept.
set -u
cd "$(dirname "$0")"
# lingua dei messaggi: italiano se il sistema e in italiano, altrimenti inglese (VETRO_LINGUA=it|en prevale)
_l=${VETRO_LINGUA:-${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}}; case "$_l" in ""|C|POSIX) ;; *) [ -n "${VETRO_LINGUA:-}" ] || _l=${LANGUAGE:-$_l};; esac
case "$_l" in it|it[_.@:-]*) IT=1;; *) IT=;; esac
t(){ if [ -n "$IT" ]; then echo "$1"; else echo "$2"; fi; }
BIN=$HOME/.local/bin; CONF=${XDG_CONFIG_HOME:-$HOME/.config}
DATI=${XDG_DATA_HOME:-$HOME/.local/share}/vetro; PRIMA=$DATI/prima; U=$(id -u)
xfconf-query -l >/dev/null || { t "Esegui questo script dentro la sessione XFCE." "Run this script inside the XFCE session."; exit 1; }
"$BIN/vetro-pannello" --ambiente-base 2>/dev/null; "$BIN/vetro-pannello" --profilo-normale 2>/dev/null; sleep 1      # rimettono spazi, energia, schermo e scorciatoie
chiudi(){ local n=${1:0:15} s=TERM; for i in $(seq 40); do pkill -$s -u "$U" -x "$n" || return 0; [ $i -lt 30 ] || s=KILL; sleep .1; done; }      # il sistema tiene solo 15 lettere del nome
for p in vetro-pannello vetro-sfondo vetro-finestre vetro-cattura vetro-scorciatoie; do chiudi $p; done
rm -f "$CONF"/autostart/vetro-{pannello,sfondo,scorciatoie,finestre,dischi}.desktop
if [ -e "$PRIMA/valori" ]; then
  while IFS='|' read -r c p ty v; do
    if [ "$ty" = - ]; then xfconf-query -c "$c" -p "$p" -r; else xfconf-query -c "$c" -p "$p" -n -t "$ty" -s "$v"; fi
  done <"$PRIMA/valori"
  if [ -e "$PRIMA/sessione" ]; then
    while IFS='|' read -r p ty v; do
      if [ "$ty" = array ]; then IFS=$'\037' read -ra e <<<"$v"; a=(); for x in "${e[@]}"; do a+=(-t string -s "$x"); done; xfconf-query -c xfce4-session -p "/sessions/Failsafe/$p" -n -a "${a[@]}"
      else xfconf-query -c xfce4-session -p "/sessions/Failsafe/$p" -n -t "$ty" -s "$v"; fi
    done <"$PRIMA/sessione"
  else xfconf-query -c xfce4-session -p /sessions/Failsafe/Client2_Command -n -a -t string -s xfce4-panel; fi      # installazioni delle prime versioni
  setsid xfdesktop >/dev/null 2>&1 </dev/null & setsid xfce4-panel >/dev/null 2>&1 </dev/null &
fi
[ -e "$PRIMA/scorciatoie" ] && "$BIN/vetro-scorciatoie" ripristina "$PRIMA/scorciatoie"
[ -e "$HOME/.xprofile" ] && { sed -i '/^# >>> vetro-tasti$/,/^# <<< vetro-tasti$/d' "$HOME/.xprofile"; [ -s "$HOME/.xprofile" ] || rm -f "$HOME/.xprofile"; }
rm -f "${XDG_GREETER_DATA_DIR:-/var/lib/lightdm-data/$(id -un)}/vetro-sfondo.ini"
# cio che Vetro ha scritto per gli altri programmi: si toglie solo se e ancora nostro
G4=$CONF/gtk-4.0/gtk.css; grep -qs 'Scritto da Vetro' "$G4" && rm -f "$G4"
if [ -s "$PRIMA/schema" ]; then gsettings set org.gnome.desktop.interface color-scheme "$(cat "$PRIMA/schema")" 2>/dev/null; fi
for q in qt5ct qt6ct; do rm -f "$CONF/$q/colors/Vetro.conf"; [ -e "$CONF/$q/$q.conf" ] && sed -i -E '/^color_scheme_path=.*colors\/Vetro.conf$/d; s/^custom_palette=true$/custom_palette=false/; /^icon_theme=Vetro$/d' "$CONF/$q/$q.conf"; done
if [ -e "$PRIMA/xprofile" ] && [ -e "$HOME/.xprofile" ]; then sed -i '/^# >>> vetro$/,/^# <<< vetro$/d' "$HOME/.xprofile"; [ -s "$HOME/.xprofile" ] || rm -f "$HOME/.xprofile"; fi
F=${XDG_DATA_HOME:-$HOME/.local/share}/flatpak/overrides/global
if [ -e "$PRIMA/flatpak" ] && [ -e "$F" ]; then
  for v in '~\/.themes:ro' 'xdg-data\/icons:ro' 'xdg-config\/gtk-3.0:ro' 'xdg-config\/gtk-4.0:ro'; do sed -i -E "/^filesystems=/s/(=|;)$v(;|\$)/\1/" "$F"; done; sed -i '/^filesystems=$/d' "$F"
  grep -q = "$F" || rm -f "$F"
fi
rm -rf "$PRIMA" "$HOME/.themes/Vetro-A" "$HOME/.themes/Vetro-B" "${XDG_DATA_HOME:-$HOME/.local/share}/icons/Vetro" "$HOME/.themes/Vetro" "$HOME/.local/lib/vetro"
for i in icone/simboli/*.svg; do rm -f "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/actions/${i##*/}"; done
rm -f "$HOME/.local/share/applications/vetro-impostazioni.desktop"; rm -rf "$DATI/anteprime"; rm -f "$DATI/scorciatoie/prima-dello-schema.ini" "$DATI/appunti-fissati.ini" "$DATI/stato.ini" "$DATI/modi.ini"; rm -rf "${XDG_CACHE_HOME:-$HOME/.cache}/vetro"
xrandr 2>/dev/null | awk '/ connected/{print $1}' | while read -r m; do xrandr --output "$m" --gamma 1:1:1 2>/dev/null; done   # toglie la luce notturna
rm -f "$BIN"/vetro-{pannello,sfondo,scorciatoie,finestre,cattura,eventi,tasti}
t "XFCE è tornato com'era." "XFCE is back as it was."
[ -e /etc/lightdm/lightdm.conf.d/95-vetro.conf ] && t "La schermata di accesso si toglie a parte: sudo ./accesso/install.sh --remove" "The login screen is removed separately: sudo ./accesso/install.sh --remove" || true
