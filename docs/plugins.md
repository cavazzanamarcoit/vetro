# Plugins

Everything in the panel is a plugin. Add, remove and reorder them in Vetro settings › Panel, or in
[`pannello.ini`](configuration.md#pannelloini). The options go in a section with the name of the plugin:

```ini
[orologio]
formato = %H:%M
```

The same plugin can appear more than once with a suffix: `script:mail`, `script:uptime`, each with its own section.

## Included

| Plugin | What it does | Options |
|---|---|---|
| `menu` | Applications, files, calculations, emoji, and a button for the XFCE Settings Manager | `icona`, `testo` (text next to it), `larghezza`, `altezza`, `cerca_file` (search files), `cartelle` (folders to search), `calcoli`, `tasto_super` (open with Super) |
| `lanciatori` | Program launchers | `applicazioni`: `.desktop` names, comma separated |
| `spazi` | Workspaces | `stile`: `numeri` or `pallini` (dots); `animazione`; `passo` |
| `finestre` | Open windows, with thumbnails | `titoli`: `attiva`, `tutti`, `nessuno`; `animazioni`; `tutti_gli_spazi`; `larghezza`; `anteprime` |
| `vassoio` | System tray | `nascondi`: icons to hide |
| `volume` | Volume; the wheel changes it | `passo` (%); `mixer` (command) |
| `batteria` | Battery; appears only if there is one | `percentuale` |
| `controlli` | Wi-Fi, Bluetooth, volume, brightness, night light | `luce`: `a mano` (by hand), `tramonto` (sunset), `orario` (schedule); `luce_da`, `luce_a`; `calore` |
| `ambienti` | Environments and profiles | `nome` |
| `sistema` | CPU and memory | `stile`: `testo`, `barre`, `anelli`, `grafico` (text, bars, rings, graph); `valori`; `mostra`: `entrambi`, `processore`, `memoria`; `ogni` (seconds); `colore_cpu`, `colore_ram` |
| `temperatura` | CPU and graphics card temperature; appears only if there are sensors | `mostra`: `entrambi`, `processore`, `grafica`; `nomi` (write CPU and GPU); `gradi`: `celsius`, `fahrenheit`; `ogni` (seconds); `caldo`, `rovente` (orange and red from, in °C) |
| `musica` | What is playing; appears only when something is | `titolo`; `larghezza`; `copertine_rete` (download covers) |
| `disposizioni` | Saved window layouts | `spazi` (restore the workspace too) |
| `appunti` | Clipboard history | `quante` (how many); `immagini`; `incolla` (paste at once); `ricorda` (keep pinned texts on disk) |
| `legenda` | The keys in use | `colonne`; `altre` (custom shortcuts too) |
| `meteo` | Weather | `temperatura`; `gradi`: `celsius`, `fahrenheit`; `aggiorna` (minutes) |
| `orologio` | Clock, calendar, events, timer | `formato`; `grandezza` (size, in %); `suggerimento` (tooltip); `eventi`; `timer`; `suono` |
| `notifiche` | Notifications, replacing XFCE's | `posizione`; `durata`; `larghezza`; `schermo_intero` (silent in full screen) |
| `sessione` | Lock, suspend, log out, restart, shut down | |
| `script` | The output of any command | `comando`; `ogni` (seconds, 0 = once); `icona`; `clic` (command on click) |
| `separatore` | Line, space or spring | `aspetto`: `riga`, `spazio`, `elastico`; `dimensione` |

Many plugins also accept `icona` (icon name).

## The quick way: script

No programming needed. This shows the free space and opens the file manager on click:

```ini
[barra:principale]
fine = script:disk,orologio

[script:disk]
comando = df -h / --output=avail | tail -1
ogni = 60
icona = drive-harddisk-symbolic
clic = thunar /
```

## Writing one in C

A plugin is a shared library with one required function. Save this as `src/plugin/saluto.c`:

```c
#include "vetro-plugin.h"

G_MODULE_EXPORT const char vetro_nome[] = "Greeting";
G_MODULE_EXPORT const char vetro_opzioni[] = "testo|testo|Hello|Text to show";

GtkWidget *vetro_crea(VetroContesto *c)
{
    char *t = vetro_testo(c, "testo", "Hello");
    GtkWidget *l = gtk_label_new(t);
    g_free(t);
    return l;
}
```

Run `./install.sh --build`. It appears in Vetro settings › Panel, option included.

| Symbol | Meaning |
|---|---|
| `vetro_crea` | Required. Creates and returns the widget |
| `vetro_nome` | Name shown in the settings |
| `vetro_opzioni` | One option per line: `key\|type\|default\|description` |

Option types: `testo` (text), `numero` (number), `si-no` (switch), `colore` (color), `scala MIN MAX STEP` (slider), or
the choices separated by `/`.

### What the panel offers

From [`src/vetro-plugin.h`](../src/vetro-plugin.h):

| Function | Use |
|---|---|
| `vetro_testo`, `vetro_numero`, `vetro_si` | Read an option: text (free it with `g_free`), number, yes/no |
| `vetro_px` | A size in pixels, enlarged like the rest of the panel (`ingrandimento`) |
| `vetro_pulsante` | A flat button in the style of the panel |
| `vetro_popup`, `vetro_popup_alterna`, `vetro_popup_chiudi` | A popup anchored to a widget: create, toggle, close |
| `vetro_azione` | Register an action callable with `vetro-pannello --NAME` |
| `vetro_stato`, `vetro_stato_scrivi`, `vetro_su_stato` | Switches shared among plugins and kept after logging out |
| `vetro_indicatore` | On-screen indicator that disappears by itself |
| `vetro_avvia_app`, `vetro_su_avvio`, `vetro_lancia` | Start an application, know when one starts, run a command |
| `vetro_profilo`, `vetro_ambiente` and the like | Read and change profile and environment |

`VetroContesto` tells the plugin about its bar: `verticale` (is it vertical), `spessore` (thickness), `icona`
(recommended icon size), `lato` (side), `id` (its section).

### Rules

- The panel destroys and recreates the widgets on every reload. Close timers and external signals in the widget's
  `destroy` signal.
- Plugins run inside the panel: never block. Use GLib's asynchronous functions for files, network and commands.
- If a plugin makes the panel fall three times in a minute, the panel starts without it and says so.
- For text in two languages, `src/vetro-lingua.h` offers `T("italiano", "english")` inside functions and
  `D("italiano", "english")` in constant tables.
