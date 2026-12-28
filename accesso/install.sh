#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Schermata di accesso Vetro (LightDM). Da eseguire con sudo, dopo "make accesso" (non serve con il pacchetto già compilato):
#   sudo ./accesso/install.sh             installa, con lo sfondo che usi adesso
#   sudo ./accesso/install.sh --remove    torna alla schermata di prima
# Quella di prima resta installata e parte da sola se quella di Vetro ha un problema.
# Vetro login screen (LightDM). Run with sudo after "make accesso". The previous greeter stays
# installed and takes over by itself if the Vetro one has a problem.
set -eu
cd "$(dirname "$0")/.."
# lingua dei messaggi: italiano se il sistema e in italiano, altrimenti inglese (VETRO_LINGUA=it|en prevale)
_l=${VETRO_LINGUA:-${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}}; case "$_l" in ""|C|POSIX) ;; *) [ -n "${VETRO_LINGUA:-}" ] || _l=${LANGUAGE:-$_l};; esac
case "$_l" in it|it[_.@:-]*) IT=1;; *) IT=;; esac
t(){ if [ -n "$IT" ]; then echo "$1"; else echo "$2"; fi; }
[ "$(id -u)" = 0 ] || { t "Serve sudo: sudo $0 ${1:-}" "sudo is required: sudo $0 ${1:-}"; exit 1; }
CONF=/etc/lightdm/lightdm.conf.d/95-vetro.conf; LIB=/usr/local/lib/vetro; PRINC=/etc/lightdm/lightdm.conf
case "${1:-}" in ""|--togli|--remove) ;; *) t "Opzione sconosciuta: $1" "Unknown option: $1"; exit 1;; esac
if [ -n "${1:-}" ]; then
  rm -f "$CONF" /usr/share/xgreeters/vetro-accesso.desktop "$LIB/vetro-accesso" "$LIB/vetro-accesso-avvio" /etc/vetro/accesso.ini /etc/vetro/riserva
  [ ! -e "$PRINC" ] || sed -i 's/^#vetro# //' "$PRINC"
  rmdir "$LIB" /etc/vetro 2>/dev/null || true
  t "Tolta. Dalla prossima uscita torna la schermata di prima." "Removed. The previous login screen returns at the next logout."; exit 0
fi
# --- va bene per questo sistema? ---
command -v lightdm >/dev/null || [ -x /usr/sbin/lightdm ] || { t "Questa schermata funziona solo con LightDM, che qui non c'è." "This login screen only works with LightDM, which is not installed here."; exit 1; }
DM=$(basename "$(readlink -f /etc/systemd/system/display-manager.service 2>/dev/null || true)")
# openSUSE: un servizio generico avvia quello scelto fra le alternative
[ "$DM" != display-manager-legacy.service ] || DM=$(basename "$(readlink -f /usr/lib/X11/displaymanagers/default-displaymanager 2>/dev/null || true)").service
case "$DM" in ""|.service|lightdm.service|display-manager.service|default-displaymanager.service) ;; *) t "Il gestore degli accessi in uso è ${DM%.service}, non LightDM: non installo nulla." "The display manager in use is ${DM%.service}, not LightDM: nothing installed."; exit 1;; esac
# la riserva: quella in uso adesso, altrimenti una di quelle note
RIS=; G=$( { lightdm --show-config 2>&1 || /usr/sbin/lightdm --show-config 2>&1; } | sed -n 's/^\(\[[A-Z]*\]\)\{0,1\} *greeter-session=//p' | tail -1 || true)
for g in "$G" slick-greeter lightdm-gtk-greeter lightdm-default-greeter; do
  [ -n "$g" ] && [ "$g" != vetro-accesso ] || continue; d=/usr/share/xgreeters/$g.desktop; [ -e "$d" ] || continue
  e=$(sed -n 's/^Exec=//p' "$d" | head -1); command -v "${e%% *}" >/dev/null && { RIS=$e; break; }
done
[ -n "$RIS" ] || [ ! -s /etc/vetro/riserva ] || RIS=$(cat /etc/vetro/riserva)
[ -n "$RIS" ] || { t "Non trovo un'altra schermata di accesso da tenere come riserva: installa prima lightdm-gtk-greeter." "No other greeter found to keep as a fallback: install lightdm-gtk-greeter first."; exit 1; }
A=build/vetro-accesso; if [ ! -x $A ] && [ "$(cat pronto/arch 2>/dev/null)" = "$(uname -m)" ]; then A=pronto/vetro-accesso; fi
[ -x $A ] || { t "Prima compila, senza sudo: make accesso" "Build it first, without sudo: make accesso"; exit 1; }
if ldd $A | grep 'not found'; then t "Mancano queste librerie." "These libraries are missing."; exit 1; fi
U=${SUDO_USER:-}; CASA=$( [ -n "$U" ] && getent passwd "$U" | cut -d: -f6 || true ); S=$CASA/.config/vetro/sfondo.ini
mkdir -p /etc/vetro
{
  t "# Schermata di accesso Vetro. Lo sfondo segue da solo quello dell'utente; quello qui sotto vale per chi non ne ha ancora uno" "# Vetro login screen. The wallpaper follows the user's own; the one below is for users who have none yet"
  echo "[accesso]"; echo "formato_ora = %H:%M"; echo "scala = auto"
  [ -d /usr/share/icons/Bibata-Modern-Classic ] && echo "cursore = Bibata-Modern-Classic"
  echo; echo "[sfondo]"; echo "fps = 30"
  # dal file dell'utente si prendono solo valori semplici
  if [ -f "$S" ] && [ ! -L "$S" ]; then grep -E '^ *(stile|ferma|velocita|intensita|fondo|colore[1-6]) *= *[#a-z0-9._-]+ *$' "$S" || true; fi
} >/etc/vetro/accesso.ini.nuovo
chmod 644 /etc/vetro/accesso.ini.nuovo; mv /etc/vetro/accesso.ini.nuovo /etc/vetro/accesso.ini
echo "$RIS" >/etc/vetro/riserva
install -d -m755 "$LIB" /etc/lightdm/lightdm.conf.d /usr/share/xgreeters
install -o root -g root -m755 $A accesso/vetro-accesso-avvio "$LIB/"
cat >/usr/share/xgreeters/vetro-accesso.desktop <<D
[Desktop Entry]
Name=Vetro
Comment=Vetro login screen
Comment[it]=Schermata di accesso Vetro
Exec=$LIB/vetro-accesso-avvio
Type=Application
D
command -v restorecon >/dev/null && restorecon -R "$LIB" /etc/vetro 2>/dev/null || true
# lightdm.conf prevale su lightdm.conf.d: se li c'e gia una scelta la si mette da parte (--remove la riattiva)
[ ! -e "$PRINC" ] || sed -i 's/^greeter-session *=/#vetro# &/' "$PRINC"
printf '# Vetro: per tornare alla schermata di prima basta cancellare questo file / delete this file to go back\n[Seat:*]\ngreeter-session=vetro-accesso\n' >"$CONF"
t "Fatto. La vedrai alla prossima uscita o al prossimo blocco dello schermo. Riserva: $RIS" "Done. You will see it at the next logout or screen lock. Fallback: $RIS"
t "Per tornare indietro: sudo ./accesso/install.sh --remove" "To go back: sudo ./accesso/install.sh --remove"
