#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Prova la schermata con un LightDM vero ma senza privilegi, dentro Xephyr: non tocca l'accesso del computer.
#   accesso.sh FOTO.png [normale|errore|rotto|tastiera]
#   errore: manda una parola a caso;  rotto: il programma va in errore, deve aprirsi la schermata di riserva
set -u; cd "$(dirname "$0")/.."; R=$PWD; F=$(realpath "$1"); C=${2:-normale}; W=$(mktemp -d /tmp/vetro-ldm.XXXX); mkdir -p $W/{log,run,cache,xg}
P=$R/build/vetro-accesso; [ $C = rotto ] && P=/bin/false
printf '#!/bin/bash\nexport VETRO_ACCESSO=%s\nxrandr -s %s 2>/dev/null\nexec bash %s/accesso/vetro-accesso-avvio\n' $P ${MISURA:-1280x720} $R >$W/via; chmod +x $W/via
printf '[Desktop Entry]\nName=p\nExec=%s/via\nType=Application\n' $W >$W/xg/vetro-prova.desktop
printf '[LightDM]\ngreeters-directory=%s/xg\n[Seat:*]\ngreeter-session=vetro-prova\ngreeter-wrapper=/usr/bin/env\n' $W >$W/c.conf
lightdm --test-mode -d -c $W/c.conf --log-dir=$W/log --run-dir=$W/run --cache-dir=$W/cache >$W/uscita 2>&1 & L=$!
sleep 4; A=$(find $W/run -type f -name ':*' | head -1); D=$(basename "${A:-:x}"); x(){ XAUTHORITY=$A DISPLAY=$D "$@"; }
[ $C = errore ] && { x xdotool type prova-a-caso; x xdotool key Return; sleep 4; }
[ $C = tastiera ] && { eval $(x xdotool getdisplaygeometry --shell); x xdotool mousemove $((WIDTH-94)) $((HEIGHT-28)) click 1; sleep 1; for k in "281 495" "512 675" "281 540"; do x xdotool mousemove $k; sleep .2; x xdotool click 1; sleep .3; done; }
x xfce4-screenshooter -f -s "$F" 2>/dev/null || x import -window root "$F"
echo "[$C] schermo $D $(x xdotool getdisplaygeometry), programmi: $(pgrep -u $(id -u) -a -f '^(slick-greeter|.*build/vetro-accesso)' | cut -d' ' -f2 | tr '\n' ' ')"
grep -iE 'greeter connected|authenticated|return value [1-9]|prompt|failure|continue auth' $W/log/lightdm.log | tail -8; grep -v 'CK session' $W/log/seat0-greeter.log 2>/dev/null | grep . | tail -6
kill $L; wait $L 2>/dev/null; sleep .5; rm -rf $W
