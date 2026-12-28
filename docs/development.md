# Development

Comments and names in the code are Italian. This page is the map.

## Layout

| Path | Content |
|---|---|
| `src/vetro-pannello.c` | Panel: bars, plugins, popups, guardian process |
| `src/vetro-preferenze.c` | Settings window |
| `src/vetro-modi.c`, `src/vetro-colori.c` | Environments and profiles; accent color and themes |
| `src/plugin/*.c` | Plugins, one file each |
| `src/vetro-sfondo.c`, `src/vetro-scene.h`, `src/vetro-scene2.h` | Wallpaper engine and scenes |
| `src/vetro-finestre.c`, `src/vetro-vive.h`, `src/vetro-contorno.h` | Tiling; snapping, corners, gestures; active window outline |
| `src/vetro-scorciatoie.c` | Shortcut keeper |
| `src/vetro-cattura.c`, `src/vetro-eventi.c`, `src/vetro-accesso.c` | Screenshots, calendar events, login screen |
| `src/vetro-lingua.h` | The two languages |
| `accesso/` | Login screen installer and launcher |
| `conf/`, `conf/en/` | Default configuration, Italian and English comments |
| `tema/`, `icone/` | GTK and xfwm4 theme; icon theme and the scripts that make it |
| `prove/` | Tests (*prove*) |

## How it stays light

- **Wallpaper.** Pure Xlib with shared memory, no toolkit. The scene is painted once; at each frame only the tiles
  touched by something moving are redrawn and sent. It stops when covered, when the screen is off and on another
  virtual terminal.
- **Panel.** One process for all the plugins, plus a tiny guardian that restarts it. Nothing polls when a signal
  exists; popups are built the first time they are opened.
- **Windows.** The resident process only wakes up for X events.

## Build

```sh
make                # everything, into build/
make accesso        # the login screen (needs LightDM's library)
make icone          # rebuild the icon package (needs papirus-icon-theme)
make pacchetto      # the prebuilt archive, into build/pacchetto/
```

Libraries: GTK 3, GIO, libwnck 3, X11, Xext, Xi, Xrandr, Xcomposite, Xrender. `pacchetto` should run on the oldest
distribution to support, because programs built against an old glibc also run on newer ones. The published archive is
built on Debian 11.

`vetro-eventi` is left out of the archive: it depends on the exact version of Evolution Data Server.

## Tests

They run in a nested X server (Xephyr) with their own D-Bus session, configuration and data, so your desktop is not
touched. You need `xserver-xephyr`, `xdotool`, `python3-gi` and an XFCE session.

```sh
make
prove/isola.sh notifiche            # one test: prove/NAME.py
prove/isola.sh vive /tmp/pictures   # and keep the screenshots
prove/menu.sh; prove/appunti.sh; prove/scorciatoie.sh
```

`grandezza` also makes sense on other screens: `VETRO_MISURA=3840x2160 prove/isola.sh grandezza`.

`VETRO_SCHERMO=N` chooses the display, to run several at once (no more than four or five). Output is in Italian: `OK`
and `ERRORE`, then `Tutto riuscito` (all passed). They expect the default 1280×800 screen.

### Stress

`prove/stress.py` attacks everything with random but repeatable sequences: clicks and keys, windows opened and closed,
floods of malformed notifications and huge clipboards, broken configuration files, resolution changes, wallpaper
changes, settings and capture windows. Programs, network and power commands are replaced by harmless fakes.

```sh
SEME=7 STRESS="tocchi raffiche" DURATA=30 VETRO_TEMPO=120 prove/isola.sh stress
```

| Variable | Meaning |
|---|---|
| `SEME` | Seed: the same number repeats the same sequence |
| `STRESS` | Parts: `tocchi` (input), `finestre` (windows), `raffiche` (floods), `file` (files), `scene` (wallpapers), `finestrelle` (settings, capture) |
| `DURATA` | Seconds for each part |
| `VETRO_TEMPO` | Overall time limit |

To look for memory errors, build with
`make CFLAGS="-O1 -g -fsanitize=address,undefined" LDFLAGS="-fsanitize=address,undefined"` and run with
`ASAN_OPTIONS=detect_leaks=0`.

### Login screen

`prove/accesso.sh PICTURE.png [normale|errore|rotto|tastiera]` starts an isolated LightDM: normal, wrong password,
broken greeter (the fallback must appear), keyboard. One at a time.
`build/vetro-accesso --prova 3` shows it in a window; the password is `vetro`.

## Contributing

Issues and pull requests are welcome in English or Italian. Please say which distribution and XFCE version you use, and
attach `~/.local/share/vetro/*.log` after checking there is nothing personal in it. Reports from real hardware are the
most useful: touchpads, brightness, batteries, several monitors.
