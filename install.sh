#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Installa Vetro per l'utente corrente. Va eseguito dentro la sessione XFCE, senza sudo: se mancano
# dei pacchetti li installa da solo, chiedendo la password una volta.
# Installs Vetro for the current user. Run it inside the XFCE session, without sudo: missing packages
# are installed automatically, asking for the password once.
#   ./install.sh                     tutto / everything
#   ./install.sh --login             anche la schermata di accesso (LightDM) / the login screen too
#   ./install.sh --shortcuts-only    solo il custode delle scorciatoie / only the shortcut keeper
#   ./install.sh --no-deps           non installa pacchetti, dice solo quali mancano / only lists missing packages
#   ./install.sh --build             compila anche se ci sono i programmi già pronti / build even if prebuilt programs are included
set -eu
cd "$(dirname "$0")"
# lingua dei messaggi: italiano se il sistema e in italiano, altrimenti inglese (VETRO_LINGUA=it|en prevale)
_l=${VETRO_LINGUA:-${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}}; case "$_l" in ""|C|POSIX) ;; *) [ -n "${VETRO_LINGUA:-}" ] || _l=${LANGUAGE:-$_l};; esac
case "$_l" in it|it[_.@:-]*) IT=1;; *) IT=;; esac
t(){ if [ -n "$IT" ]; then echo "$1"; else echo "$2"; fi; }
BIN=$HOME/.local/bin; LIB=$HOME/.local/lib/vetro; CONF=${XDG_CONFIG_HOME:-$HOME/.config}
DATI=${XDG_DATA_HOME:-$HOME/.local/share}/vetro; AUTO=$CONF/autostart; PRIMA=$DATI/prima
SOLO=no; ACCESSO=no; DIPENDENZE=si; COMPILA=no
for a; do case "$a" in
  --solo-scorciatoie|--shortcuts-only) SOLO=si;; --accesso|--login) ACCESSO=si;; --senza-pacchetti|--no-deps) DIPENDENZE=no;; --compila|--build) COMPILA=si;;
  -h|--help) sed -n '3,/^set/{/^#/s/^# \{0,1\}//p}' "$0"; exit 0;;
  *) t "Opzione sconosciuta: $a (vedi --help)" "Unknown option: $a (see --help)"; exit 1;;
esac; done
no(){ t "$@" >&2; exit 1; }

# --- il sistema va bene? Conta la versione di XFCE, non la distribuzione ---
MINIMA=4.16
[ "$(id -u)" != 0 ] || no "Esegui senza sudo, con il tuo utente." "Run it without sudo, as your own user."
case "$HOME" in *[!A-Za-z0-9/._@+-]*) no "La cartella personale ($HOME) contiene spazi o caratteri particolari: Vetro non li gestisce." "Your home folder ($HOME) contains spaces or special characters: Vetro does not support them.";; esac
[ "${XDG_SESSION_TYPE:-x11}" != wayland ] || no "Vetro funziona con XFCE su X11: questa sessione è Wayland." "Vetro works with XFCE on X11: this is a Wayland session."
command -v xfconf-query >/dev/null && xfconf-query -l >/dev/null 2>&1 || no "Esegui questo script dentro la sessione XFCE." "Run this script inside the XFCE session."
V=$(xfwm4 --version 2>/dev/null | grep -oE '[0-9]+\.[0-9]+(\.[0-9]+)?' | head -1 || true)
if [ -z "$V" ] || [ "$(printf '%s\n' $MINIMA "$V" | sort -V | head -1)" != $MINIMA ]; then no "Serve XFCE $MINIMA o successivo (trovato: ${V:-nessuno})." "XFCE $MINIMA or later is required (found: ${V:-none})."; fi

# nel pacchetto della pagina Releases i programmi sono gia compilati (cartella pronto): se vanno bene per questo sistema non serve il compilatore
B=build
if [ $COMPILA = no ] && [ "$(cat pronto/arch 2>/dev/null)" = "$(uname -m)" ] && ! LC_ALL=C ldd pronto/vetro-* pronto/plugin/*.so 2>&1 | grep -q "version .* not found"; then B=pronto; fi

# --- cio che manca: indispensabile (per compilare) e utile (qualche funzione non ci sarebbe) ---
if [ $SOLO = si ]; then LIBRERIE="gio-unix-2.0"; else LIBRERIE="gtk+-3.0 gmodule-export-2.0 gio-unix-2.0 libwnck-3.0 x11 xext xi xrandr xcomposite xrender"; fi
UTILI="curl pactl xmodmap xrandr"; [ $SOLO = no ] || UTILI=
trova(){ ls /usr/lib/*/$1 /usr/lib64/$1 /usr/lib/$1 2>/dev/null | grep -q .; }
manca(){
  M=; for c in tar xz pgrep setsid awk $([ $B = pronto ] || echo "${CC:-gcc}" make pkg-config); do command -v "$c" >/dev/null || M="$M $c"; done
  if [ $B = pronto ]; then
    p=pronto/vetro-scorciatoie; [ $SOLO = si ] || p="pronto/vetro-[cfps]* pronto/plugin/*.so"
    M="$M$(LC_ALL=C ldd $p 2>/dev/null | awk '/not found/ && !v[$1]++ {printf " %s", $1}')"
  elif command -v pkg-config >/dev/null; then for l in $LIBRERIE; do pkg-config --exists "$l" || M="$M $l"; done; fi
  [ $B = pronto ] || printf '#include <stdio.h>\nint main(void){return 0;}\n' | "${CC:-gcc}" -x c - -o /dev/null 2>/dev/null || case "$M" in *"${CC:-gcc}"*) ;; *) M="$M libc-dev";; esac
  U=; for c in $UTILI; do command -v "$c" >/dev/null || U="$U $c"; done
  # le icone sono SVG: serve il lettore (con GTK recente passa da glycin, che vuole comunque librsvg)
  if [ $SOLO = no ]; then trova librsvg-2.so.2 && { trova 'gdk-pixbuf-2.0/2.10.0/loaders/*svg*' || ls /usr/lib*/glycin-loaders/*/*svg /usr/libexec/glycin-loaders/*/*svg 2>/dev/null | grep -q .; } || M="$M librsvg"; fi
  if [ $ACCESSO = si ]; then trova liblightdm-gobject-1.so.0 || M="$M liblightdm-gobject"; fi
}
manca
if [ -n "$M$U" ]; then
  # nomi dei pacchetti, distribuzione per distribuzione
  AGGIORNA=true
  if command -v apt-get >/dev/null; then METTI="env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends"; AGGIORNA="apt-get update -q"
    P1="gcc libc6-dev make pkg-config xz-utils procps libgtk-3-dev libwnck-3-dev librsvg2-common libxext-dev libxi-dev libxrandr-dev libxcomposite-dev libxrender-dev"; P2="curl pulseaudio-utils x11-xserver-utils"; PL=liblightdm-gobject-1-0
    [ $B = build ] || P1="tar xz-utils procps libwnck-3-0 librsvg2-common libxi6 libxrandr2 libxcomposite1 libxrender1"
  elif command -v dnf >/dev/null; then METTI="dnf install -y"
    P1="gcc glibc-devel make pkgconf-pkg-config xz tar procps-ng gawk gtk3-devel libwnck3-devel librsvg2 libXext-devel libXi-devel libXrandr-devel libXcomposite-devel libXrender-devel"; P2="curl pulseaudio-utils xmodmap xrandr"; PL=lightdm-gobject
    [ $B = build ] || P1="tar xz procps-ng gawk libwnck3 librsvg2 libXi libXrandr libXcomposite libXrender"
  elif command -v pacman >/dev/null; then METTI="pacman -S --needed --noconfirm"
    P1="gcc make pkgconf xz tar procps-ng gawk gtk3 libwnck3 librsvg libxext libxi libxrandr libxcomposite libxrender"; P2="curl libpulse xorg-xmodmap xorg-xrandr"; PL=lightdm
    [ $B = build ] || P1="tar xz procps-ng gawk libwnck3 librsvg libxi libxrandr libxcomposite libxrender"
  elif command -v zypper >/dev/null; then METTI="zypper --non-interactive install --no-recommends"
    P1="gcc glibc-devel make pkg-config xz tar procps gawk gtk3-devel libwnck-devel gdk-pixbuf-loader-rsvg libXext-devel libXi-devel libXrandr-devel libXcomposite-devel libXrender-devel"; P2="curl pulseaudio-utils xmodmap xrandr"; PL=liblightdm-gobject-1-0
    [ $B = build ] || P1="tar xz procps gawk libwnck-3-0 gdk-pixbuf-loader-rsvg libXi6 libXrandr2 libXcomposite1 libXrender1"
  else METTI=; fi
  [ -z "$M" ] || t "Mancano:$M" "Missing:$M"
  [ -z "$U" ] || t "Consigliati, mancano:$U" "Recommended, missing:$U"
  if [ -z "$METTI" ]; then
    [ -z "$M" ] || no "Non conosco il gestore dei pacchetti di questa distribuzione: installa i pacchetti di sviluppo (-dev o -devel) di gtk3, libwnck3, libXi, libXrandr, libXcomposite, e gcc, make, pkg-config." "Unknown package manager: install the development packages (-dev or -devel) of gtk3, libwnck3, libXi, libXrandr, libXcomposite, plus gcc, make, pkg-config."
  else
    [ -n "$M" ] || P1=; [ -n "$U" ] || P2=; [ $SOLO = no ] || { P1=$(echo "$P1" | sed 's/libgtk-3-dev.*/libglib2.0-dev/; s/ gtk3-devel.*/ glib2-devel/; s/ gtk3 .*/ glib2/'); P2=; }; [ $ACCESSO = no ] || P1="$P1 $PL"
    # una sola richiesta di password; quelli consigliati uno alla volta: se uno non esiste, pazienza
    CMD="$AGGIORNA; "; [ -z "$P1" ] || CMD="$CMD$METTI $P1 || exit 1; "; for p in $P2; do CMD="$CMD$METTI $p || true; "; done
    if [ $DIPENDENZE = no ]; then t "Si installano con: sudo $METTI $P1 $P2" "Install them with: sudo $METTI $P1 $P2"; [ -z "$M" ] || exit 1
    else
      t "Li installo ora (serve la password di amministratore):" "Installing them now (administrator password needed):"; echo "  $P1 $P2"
      if command -v sudo >/dev/null; then R="sudo"; elif command -v pkexec >/dev/null; then R=pkexec; else no "Serve sudo. Da amministratore: $METTI $P1 $P2" "sudo is required. As administrator: $METTI $P1 $P2"; fi
      $R sh -c "$CMD" || { [ -z "$M" ] || no "Installazione dei pacchetti non riuscita." "Package installation failed."; }
      manca; [ -z "$M" ] || no "Mancano ancora:$M" "Still missing:$M"
      [ -z "$U" ] || t "Senza$U qualche funzione non sarà disponibile, il resto sì." "Without$U some features will not be available; everything else will."
    fi
  fi
fi

if [ $B = pronto ]; then t "Uso i programmi già compilati" "Using the prebuilt programs"
else t "Compilo…" "Building…"; fi
if [ $B = pronto ]; then :; elif [ $SOLO = si ]; then make -s build/vetro-scorciatoie; else make -s -j"$(nproc)"; [ $ACCESSO = no ] || make -s accesso; fi
mkdir -p "$BIN" "$LIB/plugin" "$AUTO" "$PRIMA" "$CONF/vetro" "${XDG_CACHE_HOME:-$HOME/.cache}/vetro"
chmod 700 "$DATI" "$CONF/vetro" "${XDG_CACHE_HOME:-$HOME/.cache}/vetro"      # appunti fissati, luogo del meteo: solo per te

avvio(){ cat >"$AUTO/$1.desktop" <<D
[Desktop Entry]
Type=Application
Name=$2
Name[it]=$3
Exec=$BIN/$1 ${4:-}
OnlyShowIn=XFCE;
X-XFCE-Autostart-Override=true
D
}
parti(){ setsid "$BIN/$1" ${2:-} >"$DATI/$1.log" 2>&1 </dev/null & }
ferma(){ pkill -u "$(id -u)" -x "${1:0:15}" 2>/dev/null || true; for _ in $(seq 30); do pgrep -u "$(id -u)" -x "${1:0:15}" >/dev/null || return 0; sleep .1; done; }

# --- scorciatoie: prima si salva com'erano, poi si modificano ---
# appena creata una sessione, XFCE ci mette un momento a scrivere quelle di partenza
for _ in $(seq 40); do xfconf-query -c xfce4-keyboard-shortcuts -p /commands/custom/override >/dev/null 2>&1 && break; sleep .5; done
ferma vetro-scorciatoie
install -m755 $B/vetro-scorciatoie "$BIN/"
if [ ! -e "$PRIMA/scorciatoie" ]; then
  "$BIN/vetro-scorciatoie" salva; f=$("$BIN/vetro-scorciatoie" copie | head -1)
  cp "$DATI/scorciatoie/copie/$f" "$PRIMA/scorciatoie"
fi
"$BIN/vetro-scorciatoie" doppioni --togli
avvio vetro-scorciatoie "Vetro shortcut keeper" "Custode delle scorciatoie" servizio

if [ $SOLO = si ]; then
  "$BIN/vetro-scorciatoie" salva; parti vetro-scorciatoie servizio
  t "Custode attivo. Le scorciatoie perse verranno ripristinate da sole." "Keeper running. Lost shortcuts will be restored automatically."; exit 0
fi

# --- programmi, temi, configurazione (quella esistente non si tocca) ---
ferma vetro-pannello; ferma vetro-sfondo; ferma vetro-finestre
install -m755 $B/vetro-finestre $B/vetro-sfondo $B/vetro-pannello $B/vetro-cattura "$BIN/"
[ -e $B/vetro-eventi ] && install -m755 $B/vetro-eventi "$BIN/"
install -m644 $B/plugin/*.so "$LIB/plugin/"; install -m644 src/vetro-plugin.h "$LIB/"
mkdir -p "$HOME/.themes" "$CONF/vetro"; rm -rf "$HOME/.themes/Vetro"; cp -r tema/Vetro "$HOME/.themes/"
if [ -n "$IT" ]; then MODELLI=conf; else MODELLI=conf/en; fi
for f in $MODELLI/*.ini; do [ -e "$CONF/vetro/$(basename "$f")" ] || cp "$f" "$CONF/vetro/"; done

# imposta CANALE PROPRIETA TIPO VALORE, ricordando il valore precedente una sola volta
imposta(){
  if ! grep -qsF "$1|$2|" "$PRIMA/valori"; then
    if v=$(xfconf-query -c "$1" -p "$2" 2>/dev/null); then echo "$1|$2|$3|$v"; else echo "$1|$2|-|"; fi >>"$PRIMA/valori"
  fi
  xfconf-query -c "$1" -p "$2" -n -t "$3" -s "$4"
}
imposta xfwm4 /general/theme string Vetro
imposta xfwm4 /general/show_dock_shadow bool false
case "$(xfconf-query -c xsettings -p /Net/ThemeName 2>/dev/null || true)" in Vetro*) ;; *) imposta xsettings /Net/ThemeName string Vetro;; esac      # Vetro-A e Vetro-B li alterna il pannello
[ -e "$PRIMA/schema" ] || gsettings get org.gnome.desktop.interface color-scheme >"$PRIMA/schema" 2>/dev/null || true
# icone: si scompattano sempre, si attivano solo la prima volta (poi vale la scelta dell'utente)
ICONE=${XDG_DATA_HOME:-$HOME/.local/share}/icons
mkdir -p "$ICONE/hicolor/scalable/actions"; install -m644 icone/simboli/*.svg "$ICONE/hicolor/scalable/actions/"      # riserva: valgono solo dove il tema in uso non li ha
if [ -e icone/Vetro.tar.xz ]; then
  mkdir -p "$ICONE"; rm -rf "$ICONE/Vetro"; tar xJf icone/Vetro.tar.xz -C "$ICONE"
  gtk-update-icon-cache -qf "$ICONE/Vetro" 2>/dev/null || true
  [ -e "$PRIMA/icone" ] || { imposta xsettings /Net/IconThemeName string Vetro; touch "$PRIMA/icone"; }
fi
for m in top bottom left right; do imposta xfwm4 /general/margin_$m int "$(xfconf-query -c xfwm4 -p /general/margin_$m 2>/dev/null || echo 0)"; done   # solo per ricordarli

# aggiunto dopo: ai bordi aggancia Vetro, con anteprima; angolo in alto a sinistra = tutte le finestre
if [ ! -e "$PRIMA/aggancio" ]; then
imposta xfwm4 /general/tile_on_move bool false; imposta xfwm4 /general/wrap_windows bool false
grep -q '^angolo_' "$CONF/vetro/finestre.ini" || sed -i '0,/^\[finestre\]/s//&\nangolo_alto_sinistra=panoramica/' "$CONF/vetro/finestre.ini"
touch "$PRIMA/aggancio"
fi
# programmi Flatpak: possono leggere (non scrivere) temi, icone e colori
if [ ! -e "$PRIMA/flatpak" ] && command -v flatpak >/dev/null; then
flatpak override --user --filesystem=~/.themes:ro --filesystem=xdg-data/icons:ro --filesystem=xdg-config/gtk-3.0:ro --filesystem=xdg-config/gtk-4.0:ro && touch "$PRIMA/flatpak" || true
fi
# programmi Qt: solo se c'e qt5ct o qt6ct, e solo se non e gia stato deciso altro
if [ ! -e "$PRIMA/xprofile" ]; then
[ ! -s "$HOME/.xprofile" ] || [ -z "$(tail -c1 "$HOME/.xprofile")" ] || echo >>"$HOME/.xprofile"
cat >>"$HOME/.xprofile" <<'D'
# >>> vetro
if [ -z "$QT_QPA_PLATFORMTHEME" ]; then
  if command -v qt5ct >/dev/null; then export QT_QPA_PLATFORMTHEME=qt5ct; elif command -v qt6ct >/dev/null; then export QT_QPA_PLATFORMTHEME=qt6ct; fi
fi
# <<< vetro
D
touch "$PRIMA/xprofile"
fi

# --- sessione: xfce4-panel e xfdesktop restano installati ma non partono ---
# L'elenco dei programmi di partenza cambia da una distribuzione all'altra: si tolgono quei due e gli altri scalano.
# Com'era prima resta in $PRIMA/sessione (gli elementi di un comando sono separati dal carattere 31).
S=/sessions/Failsafe; Q="xfconf-query -c xfce4-session"
if [ ! -e "$PRIMA/sessione" ] && ! grep -qsF "xfce4-session|$S/Count|" "$PRIMA/valori"; then
  n=$($Q -p $S/Count 2>/dev/null || echo 0); k=0; : >"$PRIMA/sessione.nuovo"; echo "Count|int|$n" >>"$PRIMA/sessione.nuovo"
  voci(){ $Q -p "$S/Client$1_Command" 2>/dev/null | sed '1,/^$/d'; }      # le prime due righe sono un'intestazione
  for i in $(seq 0 $((n - 1))); do
    mapfile -t c < <(voci "$i"); [ ${#c[@]} -gt 0 ] || continue
    p=$($Q -p "$S/Client${i}_Priority" 2>/dev/null || echo 50); (IFS=$'\037'; echo "Client${i}_Command|array|${c[*]}"; echo "Client${i}_Priority|int|$p") >>"$PRIMA/sessione.nuovo"
  done
  for i in $(seq 0 $((n - 1))); do
    mapfile -t c < <(voci "$i"); [ ${#c[@]} -gt 0 ] || continue; case "${c[0]##*/}" in xfce4-panel|xfdesktop) continue;; esac
    if [ "$k" != "$i" ]; then
      p=$($Q -p "$S/Client${i}_Priority" 2>/dev/null || echo 50); v=(); for e in "${c[@]}"; do v+=(-t string -s "$e"); done
      $Q -p "$S/Client${k}_Command" -n -a "${v[@]}"; $Q -p "$S/Client${k}_Priority" -n -t int -s "$p"
    fi; k=$((k + 1))
  done
  # ne resta almeno uno (il gestore delle finestre): altrimenti l'elenco non e quello che ci si aspetta e non si tocca
  if [ $k -gt 0 ]; then [ "$k" = "$n" ] || $Q -p $S/Count -n -t int -s $k; mv "$PRIMA/sessione.nuovo" "$PRIMA/sessione"; else rm -f "$PRIMA/sessione.nuovo"; fi
fi
avvio vetro-sfondo "Vetro animated wallpaper" "Sfondo animato Vetro"
avvio vetro-pannello "Vetro panel" "Pannello Vetro"
avvio vetro-finestre "Vetro windows" "Finestre Vetro" angoli
# Thunar in attesa monta da solo chiavette e dischi: cosi parte anche se XFCE riapre una sessione salvata
printf '[Desktop Entry]\nType=Application\nName=Disks and USB drives (Thunar)\nName[it]=Dischi e chiavette (Thunar)\nExec=thunar --daemon\nOnlyShowIn=XFCE;\n' >"$AUTO/vetro-dischi.desktop"
mkdir -p "$DATI/anteprime" "$HOME/.local/share/applications"
"$BIN/vetro-sfondo" --elenco | cut -d'|' -f1 | xargs -P4 -I{} "$BIN/vetro-sfondo" --anteprima {} "$DATI/anteprime/{}.ppm" 208 117 6 || true
cat >"$HOME/.local/share/applications/vetro-impostazioni.desktop" <<D
[Desktop Entry]
Type=Application
Name=Vetro Settings
Name[it]=Impostazioni Vetro
Comment=Wallpaper, panel, menu, windows and shortcuts
Comment[it]=Sfondo, pannello, menu, finestre e scorciatoie
Exec=$BIN/vetro-pannello --preferenze
Icon=vetro-impostazioni
Categories=Settings;
Keywords=wallpaper;animation;panel;menu;windows;shortcuts;keyboard;theme;customize;
Keywords[it]=sfondo;animazione;pannello;menu;finestre;scorciatoie;tastiera;tema;personalizza;
StartupWMClass=vetro-impostazioni
D

# --- scorciatoie: solo la prima volta, poi valgono quelle scelte dall'utente ---
if [ ! -e "$PRIMA/tasti" ]; then
C=/commands/custom; W=$BIN/vetro-finestre; M="$BIN/vetro-pannello --menu"
tasto(){ xfconf-query -c xfce4-keyboard-shortcuts -p "$C/$1" -n -t string -s "$2"; }
for k in Left Right Up Down Home End Page_Up Next; do xfconf-query -c xfce4-keyboard-shortcuts -p "/xfwm4/custom/<Super>KP_$k" -r 2>/dev/null || true; done
sleep 1   # xfwm4 deve prima lasciare i tasti
for k in "" KP_; do tasto "<Super>${k}Left" "$W sinistra"; tasto "<Super>${k}Right" "$W destra"; tasto "<Super>${k}Up" "$W sopra"; tasto "<Super>${k}Down" "$W sotto"; done
tasto "<Super>KP_Home" "$W alto-sinistra"; tasto "<Super>KP_Page_Up" "$W alto-destra"; tasto "<Super>KP_End" "$W basso-sinistra"; tasto "<Super>KP_Next" "$W basso-destra"
# le stesse caselle con BlocNum attivo
set -- 4 sinistra 6 destra 8 sopra 2 sotto 7 alto-sinistra 9 alto-destra 1 basso-sinistra 3 basso-destra
while [ $# -gt 0 ]; do tasto "<Super>KP_$1" "$W $2"; shift 2; done
tasto "<Super>1" "$W terzo-sinistra"; tasto "<Super>2" "$W terzo-centro"; tasto "<Super>3" "$W terzo-destra"
tasto "<Super>4" "$W due-terzi-sinistra"; tasto "<Super>5" "$W due-terzi-destra"; tasto "<Super>0" "$W in-tre"
tasto "<Super>Return" "$W piena"; tasto "<Super>c" "$W centro"; tasto "<Super>BackSpace" "$W libera"
# Super da solo lo gestisce il pannello: XFCE lo farebbe scattare anche con Super+altro
xfconf-query -c xfce4-keyboard-shortcuts -p "$C/Super_L" -r 2>/dev/null || true
tasto "<Alt>F1" "$M"; tasto "<Primary>Escape" "$M"
touch "$PRIMA/tasti"
fi
# aggiunta dopo: la legenda, solo se il tasto e libero
if [ ! -e "$PRIMA/tasti-legenda" ]; then
xfconf-query -c xfce4-keyboard-shortcuts -p "/commands/custom/<Super>F1" >/dev/null 2>&1 || xfconf-query -c xfce4-keyboard-shortcuts -p "/commands/custom/<Super>F1" -n -t string -s "$BIN/vetro-pannello --legenda"
touch "$PRIMA/tasti-legenda"
fi
# aggiunta dopo: la cronologia degli appunti, nel pannello e su Super+V se libero
if [ ! -e "$PRIMA/appunti" ]; then
xfconf-query -c xfce4-keyboard-shortcuts -p "/commands/custom/<Super>v" >/dev/null 2>&1 || xfconf-query -c xfce4-keyboard-shortcuts -p "/commands/custom/<Super>v" -n -t string -s "$BIN/vetro-pannello --appunti"
P=$CONF/vetro/pannello.ini
if ! grep -qE '^(inizio|centro|fine) *=.*appunti' "$P"; then
  if grep -qE '^(inizio|centro|fine) *=.*legenda' "$P"; then sed -i -E '/^(inizio|centro|fine) *=/{s/legenda/appunti,legenda/;}' "$P"
  else sed -i -E '0,/^fine *= */s//&appunti | /' "$P"; fi
fi
touch "$PRIMA/appunti"
fi
C=/commands/custom; K="xfconf-query -c xfce4-keyboard-shortcuts"; V=$BIN/vetro-pannello; P=$CONF/vetro/pannello.ini; Z='^(inizio|centro|fine) *='
libero(){ $K -p "$C/$1" >/dev/null 2>&1 || $K -p "/xfwm4/custom/$1" >/dev/null 2>&1 || $K -p "$C/$1" -n -t string -s "$2"; }
c_e(){ grep -qE "$Z(.*[ ,|])? *$1 *([,|]|\$)" "$P"; }
# nel pannello si aggiungono accanto a cio che c'e, senza togliere nulla
accanto(){ c_e "$1" && return 0; for a in $3; do c_e "$a" && { if [ $2 = dopo ]; then r="$a,$1"; else r="$1,$a"; fi; sed -i -E "0,/$Z(.*[ ,|])? *$a *([,|]|\$)/s/(^[a-z]+ *= *|[,|] *)$a( *([,|]|\$))/\1$r\2/" "$P"; return 0; }; done; sed -i -E "0,/^fine *=/s/^(fine *=.*)\$/\1 | $1/" "$P"; }
# aggiunti dopo: notifiche, controlli, musica, disposizioni, meteo, cattura
if [ ! -e "$PRIMA/centro" ]; then
cp "$P" "$PRIMA/pannello-precedente.ini"
# Stamp cambia programma solo dove c'era ancora quello di XFCE
stampa(){ case "$($K -p "$C/$1" 2>/dev/null || true)" in ""|"$2") $K -p "$C/$1" -n -t string -s "$3";; esac; }
stampa Print xfce4-screenshooter "$BIN/vetro-cattura"; stampa "<Alt>Print" "xfce4-screenshooter -w" "$BIN/vetro-cattura finestra"; stampa "<Shift>Print" "xfce4-screenshooter -r" "$BIN/vetro-cattura schermo"
libero "<Shift><Super>c" "$BIN/vetro-cattura colore"; libero "<Super>w" "$V --panoramica"; libero "<Super>a" "$V --controlli"; libero "<Super>n" "$V --notifiche"; libero "<Shift><Super>n" "$V --non-disturbare"
for i in 1 2 3 4; do libero "<Alt><Super>$i" "$V --disposizione-$i"; done
libero XF86AudioRaiseVolume "$V --volume-su"; libero XF86AudioLowerVolume "$V --volume-giu"; libero XF86AudioMute "$V --volume-muto"
libero XF86AudioPlay "$V --musica-pausa"; libero XF86AudioNext "$V --musica-avanti"; libero XF86AudioPrev "$V --musica-indietro"
accanto controlli dopo "batteria volume vassoio"; accanto notifiche dopo "orologio"; accanto meteo prima "orologio"; accanto disposizioni prima "appunti legenda meteo"
c_e musica || sed -i -E '0,/^fine *= */s//&musica | /' "$P"
touch "$PRIMA/centro"
fi
# aggiunti dopo: Alt+Tab con miniature, ambienti e profili, luminosita
if [ ! -e "$PRIMA/ambienti" ]; then
for t in "<Alt>Tab|cycle_windows_key|--finestra-dopo" "<Alt><Shift>Tab|cycle_reverse_windows_key|--finestra-prima" "<Shift><Alt>Tab|cycle_reverse_windows_key|--finestra-prima"; do
  IFS='|' read -r k era ora <<<"$t"
  [ "$($K -p "/xfwm4/custom/$k" 2>/dev/null || true)" = "$era" ] || continue
  $K -p "/xfwm4/custom/$k" -r; sleep 1; [ "$k" = "<Alt>Tab" ] || k="<Shift><Alt>ISO_Left_Tab"      # con Maiusc il tasto Tab si chiama cosi
  $K -p "$C/$k" -n -t string -s "$V $ora"
done
libero "<Super>m" "$V --ambienti"; for i in 1 2 3 4; do libero "<Primary><Super>$i" "$V --ambiente-$i"; done; libero "<Primary><Super>0" "$V --ambiente-base"
accanto ambienti dopo "controlli batteria volume"
# i tasti della luminosita passano a Vetro (che mostra l'indicatore) solo dove c'e uno schermo regolabile
if [ -n "$(ls -A /sys/class/backlight 2>/dev/null)" ]; then
  imposta xfce4-power-manager /xfce4-power-manager/handle-brightness-keys bool false
  libero XF86MonBrightnessUp "$V --luminosita-su"; libero XF86MonBrightnessDown "$V --luminosita-giu"
fi
touch "$PRIMA/ambienti"
fi
"$BIN/vetro-scorciatoie" salva
# aggiunta dopo: lo schema dei tasti con Ctrl+Alt (vetro-tasti annulla rimette quello di prima)
install -m755 tasti.sh "$BIN/vetro-tasti"
if [ ! -e "$PRIMA/schema-tasti" ]; then "$BIN/vetro-tasti" applica && touch "$PRIMA/schema-tasti"; else parti vetro-scorciatoie servizio; fi

# --- cambio al volo ---
pgrep -u "$(id -u)" -x xfdesktop >/dev/null && xfdesktop --quit || true
pgrep -u "$(id -u)" -x xfce4-panel >/dev/null && xfce4-panel --quit || true
parti vetro-sfondo; parti vetro-pannello; parti vetro-finestre angoli
[ $ACCESSO = no ] || sudo ./accesso/install.sh || t "La schermata di accesso non è stata installata; il resto sì." "The login screen was not installed; everything else was."
t "Vetro installato. Ctrl+Alt+H mostra i tasti; per tornare indietro: ./uninstall.sh" "Vetro installed. Ctrl+Alt+H shows the keys; to go back: ./uninstall.sh"
