# Configuration

Almost everything can be changed from **Vetro settings** (right click on the panel, or Ctrl + Alt + I). This page is for
those who prefer files, and for scripts.

The files live in `~/.config/vetro/`. Changes apply as soon as you save. A wrong line never stops Vetro: it is ignored
and the default is used.

| File | Content |
|---|---|
| `pannello.ini` | Panel, colors, plugin options |
| `sfondo.ini` | Wallpaper |
| `finestre.ini` | Windows, hot corners, gestures |
| `regole.ini` | Where each program opens |
| `ambienti.ini` | Environments |
| `disposizioni.ini` | Saved window layouts (written by the plugin) |
| `stile.css` | Optional: your own CSS for the panel |

Keys and values are Italian in every language, so a file works on any system. The words you need most:

| Italian | English | | Italian | English |
|---|---|---|---|---|
| `si` / `no` | yes / no | | `alto` / `basso` | top / bottom |
| `sinistra` / `destra` | left / right | | `centro` | center |
| `inizio` / `fine` | start / end | | `sfondo` | wallpaper |
| `spazi` | workspaces | | `finestre` | windows |
| `nascondi` | hide | | `nessuno`, `nessuna` | none |

## pannello.ini

Every `[barra:NAME]` section is a bar; there can be more than one. `inizio`, `centro` and `fine` list
[plugins](plugins.md) separated by commas. A `|` splits the bar into separate pieces.

```ini
[barra:principale]
posizione = basso
inizio = menu,lanciatori | spazi
centro = finestre
fine = volume,controlli | orologio,notifiche | sessione
```

| Key | Values | Meaning |
|---|---|---|
| `posizione` | `basso` `alto` `sinistra` `destra` | Side of the screen |
| `larghezza_piena` | `si` `no` | Fill the whole side |
| `allineamento` | `inizio` `centro` `fine` | Alignment when it does not fill the side |
| `spessore` | pixels | Thickness, before `ingrandimento` |
| `margine`, `spazio` | pixels | Distance from the edge, space between the pieces |
| `nascondi` | `si` `no` | Hide when not needed |

Appearance, in `[aspetto]`:

| Key | Values | Meaning |
|---|---|---|
| `tema` | `scuro` `chiaro` `automatico` | Dark, light, automatic |
| `accento` | `sfondo` `neutro` `scelto` | Accent from the wallpaper, neutral, or the one in `colore_accento` |
| `opacita` | 0–100 | Glass opacity |
| `raggio` | pixels | Corner rounding |
| `colore`, `testo` | `#rrggbb` | Background and text color |
| `ingrandimento` | 50–300, 0 = automatic | Size of text, icons and panel, in %. Automatic: 100 up to 1080 lines, 115 at 1440, 140 at 2160 (4K) |
| `ritardo` | milliseconds | Response time to clicks and hover (0 = instant) |

The options of a plugin go in a section with its name, for example `[orologio]`. See [Plugins](plugins.md).

### stile.css

Useful classes: `.pezzo` (a piece of the bar), `.voce` (an item), `.vetro-foglio` (a popup).

```css
.pezzo { border-radius: 4px; }
```

## sfondo.ini

| Key | Values | Meaning |
|---|---|---|
| `stile` | see below | The wallpaper |
| `ferma` | `si` `no` | Still image, no animation |
| `alterna` | minutes | Change by itself every N minutes (0 = never) |
| `fra` | `tutti` `scelti` | Among all, or only those listed in `rotazione` |
| `ordine` | `elenco` `caso` | In order, or random |
| `monitor` | `uguali` `diversi` `unico` | Several monitors: same on all, one each, a single picture across |
| `stile@NAME` | a wallpaper | With `diversi`: the one for that monitor (`vetro-sfondo --schermi` lists the names) |
| `fps`, `velocita`, `intensita` | numbers | Frames per second, speed, intensity |
| `copertura` | percent | Pause when windows cover this much of the screen (101 = never) |
| `fondo`, `colore1`…`colore6` | `#rrggbb` | Colors of the *Vetro* group |
| `menu` | a command | What the right click opens |

| Group | Wallpapers |
|---|---|
| Vetro | `vivo` `aurora` `onde` `polvere` `bolle` `costellazione` |
| Nature | `bosco` `mare` |
| Painting | `acquerello` `pennellate` |
| East Asia | `inchiostro` `ciliegi` `onda` |
| Future | `neon` `circuiti` |
| Mac style | `seta` `dune` |
| Pixel art | `villaggio` `incontro` `falo` `metropoli` `fondale` |
| Anime | `estate` `treno` `fuochi` `stanza` |
| Mythology | `drago` `olimpo` `yggdrasil` `kitsune` |
| Kawaii | `nuvolette` `dolcetti` |
| 2D animations | `koi` `balena` `mongolfiere` |

## finestre.ini

| Key | Values | Meaning |
|---|---|---|
| `gap`, `margine` | pixels | Space between tiled windows, and from the edge |
| `raggio` | pixels | Corner rounding (0 = square) |
| `aggancio` | `si` `no` | Snap when dragging to the edges |
| `vicine` | `si` `no` | Neighbors adapt when you resize a tiled window |
| `evidenzia` | `sempre` `lampo` `mai` | Active window outline: always, only when it changes, never |
| `evidenzia_spessore` | 1–6 | Outline thickness |
| `angolo_alto_sinistra`, `angolo_alto_destra`, `angolo_basso_sinistra`, `angolo_basso_destra` | an action | Hot corners |
| `angoli_attesa` | milliseconds | Delay before a corner acts |
| `gesti`, `dita` | `si`/`no`, 3–4 | Touchpad gestures and number of fingers (X.Org 21.1 or later) |
| `gesto_su`, `gesto_giu` | an action | Swipe up, swipe down. Sideways always changes workspace |

Actions: `nessuna` (none), `panoramica` (overview), `scrivania` (desktop), `menu`, `spazio-prima` and `spazio-dopo`
(previous and next workspace), `ambienti` (environments), `controlli` (quick controls), `notifiche`, `appunti`
(clipboard), `calendario`, `blocca` (lock).

`tasti_misura` and `mai_chiudere` are managed by the key scheme.

## regole.ini

One line per program: window class, workspace (0 = the current one), position. The names of the positions are those of
`vetro-finestre`.

```ini
[regole]
firefox = 2|piena
thunar = 0|destra
```

To find the class of a window: `xprop WM_CLASS`, then click on it.

## ambienti.ini

One section per environment, with only the keys you want to change. `pannello.ini` is never touched: going back to the
base environment restores everything.

```ini
[Study]
posizione = alto
nascosti = musica, meteo
sfondo = inchiostro
silenzio = si
```

| Key | Values |
|---|---|
| `posizione`, `larghezza_piena`, `nascondi` | as in `pannello.ini` |
| `nascosti` | plugins to remove |
| `spazi` | number of workspaces, 1–10 |
| `sfondo`, `tema`, `accento` | wallpaper, color version, accent |
| `profilo` | `normale` `batteria` `gioco` `presentazione` (normal, battery, gaming, presentation) |
| `silenzio`, `luce` | do not disturb, night light |
| `angoli` | `no` turns hot corners and gestures off |
| `disposizione` | saved layout to open, 1–4 |

Extra shortcuts for an environment can be added from the settings.

## Commands

The programs are in `~/.local/bin`. Use them in shortcuts, scripts, or the `script` plugin.

### vetro-pannello

`vetro-pannello --ACTION` opens or closes something. If its plugin is in the panel: `menu`, `legenda` (keys), `appunti`
(clipboard), `notifiche`, `non-disturbare` (do not disturb), `controlli` (quick controls), `luce-notturna` (night light),
`musica-pausa`, `musica-avanti`, `musica-indietro` (pause, next, previous), `panoramica` (overview), `disposizioni`
(layouts), `disposizione-1`…`4`, `finestra-dopo`, `finestra-prima` (next, previous window), `luminosita-su`,
`luminosita-giu` (brightness up, down), `ambienti`.

Always: `ambiente-1`…`9`, `ambiente-dopo` (next), `ambiente-base`, `profilo-normale`, `profilo-batteria`,
`profilo-gioco`, `profilo-presentazione`, `preferenze` (settings), `ricarica` (reload), `esci` (quit).

### vetro-finestre

`vetro-finestre POSITION [WINDOW-ID]` places the active window.

| Position | Meaning |
|---|---|
| `sinistra` `destra` `sopra` `sotto` | Left, right, top, bottom half |
| `alto-sinistra` `alto-destra` `basso-sinistra` `basso-destra` | Quarters |
| `terzo-sinistra` `terzo-centro` `terzo-destra` | Thirds |
| `due-terzi-sinistra` `due-terzi-destra` | Two thirds |
| `piena` `centro` `libera` | Whole area, centered, as it was before |
| `gira-sinistra` `gira-destra` `gira-centro` | Half, then one third, then two thirds at each press |
| `allarga` `stringi` | Wider, narrower, neighbors included |
| `in-tre` | The last three windows in three columns |
| `altra` | Go to the window used before this one |

### vetro-sfondo

`--elenco` lists the wallpapers, `--misura [NAME]` measures how much they weigh, `--schermi` lists the monitors,
`--anteprima NAME FILE.ppm [WIDTH HEIGHT]` saves a picture.

### vetro-scorciatoie: the shortcut keeper

XFCE can lose its keyboard shortcuts after a crash, a full disk, or two sessions overlapping. The keeper records every
change you make and puts back what disappears in bulk or without reason. Single removals made by you are respected.

```sh
vetro-scorciatoie copie                 # dated backups
vetro-scorciatoie ripristina NAME.ini   # go back to one
vetro-scorciatoie doppioni              # entries registered twice
vetro-scorciatoie salva                 # record the current ones now
```

If a script of yours changes four or more shortcuts at once, run `vetro-scorciatoie salva` right after, or the keeper
will take it for a loss.

### vetro-tasti

`vetro-tasti applica` activates the Vetro key scheme, `vetro-tasti annulla` puts back the shortcuts you had before.

## Language

Vetro follows the system: Italian if the system is Italian, English otherwise. To force it, set `VETRO_LINGUA=en` or
`VETRO_LINGUA=it` in `~/.profile`, then log in again.

## Troubleshooting

- **Something does not start.** Each program writes to `~/.local/share/vetro/NAME.log`. Vetro settings › System shows
  what is running and restarts it.
- **The numeric keypad does not resize windows in a virtual machine.** The host may keep `+` and `−` for itself: use
  those on the main keyboard.
- **A program keeps its old colors.** Recent GNOME programs pick them up when reopened. Qt programs need `qt5ct` or
  `qt6ct` installed.
- **Calendar events are missing.** They need Evolution Data Server and a source build (`./install.sh --build`).
- **Remove everything.** `./uninstall.sh`, then delete `~/.config/vetro` and `~/.local/share/vetro`. Do it in this
  order: the second folder holds the settings to go back to.
