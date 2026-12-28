# Vetro

**A light, fast, glass-styled desktop for XFCE on X11.** Panel, menu, notifications, living wallpapers, window
tiling, screenshots, icons, login screen, and a keeper that stops XFCE from forgetting your keyboard shortcuts.
Written in plain C, with one rule: everything answers immediately and costs nothing while idle.

*Vetro* is Italian for *glass*. [Leggi in italiano](LEGGIMI.md)

![Three tiled windows on the Vetro desktop](docs/img/desktop.jpg)

| Menu, calculator and emoji | All the windows | Settings |
|---|---|---|
| ![Menu](docs/img/menu.jpg) | ![Overview](docs/img/overview.jpg) | ![Settings](docs/img/settings.jpg) |

## Install

You need XFCE 4.16 or later on X11. Inside your XFCE session, without `sudo`:

1. Download `vetro-1.1.0-x86_64.tar.xz` from the [Releases page](../../releases) and extract it.
2. Open a terminal in the folder and run:

```sh
./install.sh
```

The programs in that archive are already built. The installer checks your XFCE version, installs whatever is missing
through your package manager (it asks for the password once), backs up your current settings, and starts Vetro in the
session you are using. Running it again updates Vetro and keeps your configuration.

From source, or on a processor other than x86-64:

```sh
git clone https://github.com/cavazzanamarcoit/vetro
cd vetro
./install.sh
```

Here the installer also fetches the compiler and the development packages.

| Option | What it does |
|---|---|
| `--login` | Also prepares the login screen (LightDM only), see [below](#login-screen) |
| `--shortcuts-only` | Installs only the shortcut keeper and leaves the rest of XFCE alone |
| `--no-deps` | Installs no packages; prints the command that would |
| `--build` | Compiles even when prebuilt programs are included |

### Go back

```sh
./uninstall.sh
```

XFCE returns as it was: panel, desktop, theme, session and shortcuts. Your Vetro configuration stays in
`~/.config/vetro` in case you change your mind.

## Tested distributions

What matters is the XFCE version, not the distribution. On each of these, a real XFCE session was started, Vetro was
installed, used, installed again and removed, and the session was checked against the one before.

| Distribution | XFCE | Result |
|---|---|---|
| Linux Mint 22.3 | 4.18 | Developed and used here, login screen included |
| Debian 11 | 4.16 | Works |
| Debian 12 | 4.18 | Works |
| Debian 13 | 4.20 | Works |
| Fedora 45 | 4.20 | Works |
| Arch Linux | 4.20 | Works |
| openSUSE Tumbleweed | 4.20 | Works |

Except for Mint, the tests ran in containers with a nested X server, not on installed machines. On Debian 12, Fedora,
Arch and openSUSE the login screen was installed and removed cleanly, but never shown by a real boot.
Ubuntu, Xubuntu, MX Linux, EndeavourOS and other relatives should work: expected, not verified.

**Not supported:** Wayland sessions, and home folders whose path contains spaces.

**Never tried on real hardware:** touchpad gestures, brightness keys, battery. The development machine is virtual.

## What is in it

| Program | What it does |
|---|---|
| `vetro-pannello` | The panel: menu, windows, tray, volume, clipboard, notifications, weather... Made of [plugins](docs/plugins.md) |
| `vetro-sfondo` | 35 animated wallpapers. Pauses when windows cover it |
| `vetro-finestre` | Halves, quarters and thirds with gaps, rounded corners, edge snapping, active window outline |
| `vetro-scorciatoie` | Keeps your keyboard shortcuts and restores them if XFCE loses them |
| `vetro-cattura` | Captures an area, a window or the screen; draws on it; picks colors |
| `vetro-eventi` | Reads calendar events for the clock, where Evolution Data Server is present (source builds only) |

Program names, configuration keys and values are Italian in every language, so that a configuration file works
everywhere. The interface is Italian on Italian systems and English on all the others. The
[configuration guide](docs/configuration.md) translates every key.

## Keys

Super opens the menu. **Ctrl + Alt drives the desktop**: arrows to move around, the numeric keypad to place the
window, a letter to open something. Shift gives the variant. **Ctrl + Alt + H shows them all.**

| Keys | Action |
|---|---|
| Super | Menu |
| Alt + Tab | Switch windows, with thumbnails |
| Ctrl + Alt + ← / → | Previous / next workspace (with Shift, bring the window along) |
| Ctrl + Alt + ↑ / ↓ | All the windows / the desktop |
| Ctrl + 1…4 | Go to that workspace |
| Alt + − | Close the window |
| Alt + F9 / F10 / F11 | Minimize / maximize / full screen |

The keypad is a map of the screen, whether Num Lock is on or off:

| Ctrl + Alt + | | |
|---|---|---|
| 7 corner | 8 top half | 9 corner |
| 4 left half; again one third, then two thirds | 5 centered; again the center third | 6 like 4, on the right |
| 1 corner | 2 bottom half | 3 corner |
| 0 as it was | Enter whole area | + / − wider and narrower, neighbors included |

| Ctrl + Alt + | Action |
|---|---|
| T, F, I | Terminal, Files, Vetro settings (*Impostazioni*) |
| V, P | Clipboard, pick a color |
| C, N, A | Quick controls, Notifications, Environments (Shift + N: do not disturb) |
| L, H | Lock the screen, show the keys |
| 1…4 / 0 above the letters | Environment / base environment (Shift + 1…4: saved layouts) |

On laptops the halves are on Alt + Shift + arrows and + / − are those of the main keyboard. Print, Alt + Print and Shift + Print capture an area,
the window, the screen. Alt + drag moves a window, Alt + right drag resizes it.

Good to know:

- **One key per action.** With two, XFCE's window manager listens to either of them at random. So the installer removes
  *all* your previous shortcuts, custom ones included, after backing them up. It keeps your terminal, file manager and
  lock commands, and special keys that Vetro does not use (mail, calculator...). `vetro-tasti annulla` puts everything
  back, `vetro-tasti applica` activates the scheme again (`VETRO_TASTIERINO=si` or `no` in front of it: with or without
  a keypad). To change single keys use Vetro settings › Shortcuts:
  it lists every action of XFCE and Vetro, workspaces 1 to 12 included, with a search box, and you can add your own
  commands.
- Some browsers use Ctrl + 1…4 for their tabs: here the workspace wins. Ctrl + Tab still works there.
- In a virtual machine + and − are those of the main keyboard: the host may keep the keypad ones for itself.
- The scheme also disables Ctrl + Alt + Backspace, which would kill the session.
- Some editors (JetBrains, VS Code) use Ctrl + Alt combinations of their own: the desktop ones win.

## Features

Everything can be set from one application: right click on the panel, or Ctrl + Alt + I.

### Wallpapers

![All 35 wallpapers](docs/img/wallpapers.jpg)

They are drawn live, at the size of your screen, from 4:3 to ultrawide and vertical. They can change by themselves
every few minutes, among all of them or only the ones you pick. With several monitors: the same on all, one each, or a
single picture across. `vetro-sfondo --misura` tells how much each one weighs on your machine.

### Windows

- Drag a window to a side for a half, to a corner for a quarter, to the top for the whole area, to the bottom for
  thirds. Esc cancels. Pull it away and it gets its old size back.
- Resize one of two adjacent windows and the other adapts.
- The active window has a thin outline in the accent color, also while you choose with Alt + Tab.
- Rules decide in which workspace and position a program opens. Hot corners and three-finger gestures can be assigned.
- Layouts: arrange the windows, name the arrangement, get it back with a click, missing programs included.

### Panel

- **Menu** with favorites, typo-tolerant search, files, calculations (`15% of 200`, `sqrt(2)`) and emoji (`:heart`).
- **Clipboard:** the last 50 things copied: text, images, files. Type to search, Enter pastes, Shift + Enter pastes
  without formatting, Ctrl + P pins. Entries marked as passwords by the program that copies them are skipped.
- **Notifications** with history and *do not disturb*. Remove the plugin and XFCE's own come back.
- **Quick controls:** Wi-Fi, Bluetooth, volume, audio output, brightness, night light. Only what your computer has.
- **Music, weather, calendar, timer, CPU and memory, temperatures of CPU and graphics card**, and a plugin that shows the output of any command.

### Environments and profiles

An environment changes only what you choose (panel position, wallpaper, hidden items, shortcuts...) and goes back with a
key. Profiles add to it: *battery*, *gaming*, *presentation*.

### Colors and icons

The accent color comes from the wallpaper and changes with it, also in the GTK programs already open. Dark, light or
automatic. The icon theme covers about 11,000 names.

### If something breaks

The panel restarts by itself. If it falls three times in a minute, it starts without the plugin responsible and a red
triangle tells you why.

## Login screen

For LightDM, also used to unlock the screen. With `./install.sh --login` the installer prints the last command to run:

```sh
sudo ./accesso/install.sh             # install
sudo ./accesso/install.sh --remove    # go back
```

It follows each user's wallpaper. The greeter you have now stays installed and takes over by itself if this one fails.
There is no screen reader support.

## Resources

Measured on the development machine (virtual, 10 cores, **no graphics acceleration**):

- Panel with every plugin: about 16 MB of its own memory; close to zero CPU while idle.
- Wallpaper: about 6 MB, 1 to 5 ms per frame depending on the scene; none when covered or when the screen is off.

## Privacy

Vetro talks to the network in three cases only, and never sends anything about you or your computer:

- **Weather:** only after you choose a place. [Open-Meteo](https://open-meteo.com) receives the name you search for and
  the coordinates rounded to about a kilometer.
- **Music covers:** if the player gives a web address for the cover, it is downloaded. It can be turned off.
- **Installer:** your distribution's packages.

The clipboard history stays in memory and disappears when you log out, unless you ask to keep pinned texts.

## Documentation

- [Configuration](docs/configuration.md): every file, key and command, with translations
- [Plugins](docs/plugins.md): the ones included and how to write your own
- [Development](docs/development.md): how it is made, tests, packaging
- [Italiano](LEGGIMI.md)

## License and credits

[GPL-3.0](LICENSE). The icon theme derives from [Papirus](https://github.com/PapirusDevelopmentTeam/papirus-icon-theme)
(GPL-3.0); its authors are listed in the `AUTORI` file inside `icone/Vetro.tar.xz`. Weather data by
[Open-Meteo.com](https://open-meteo.com) (CC BY 4.0).

Developed with [Claude Code](https://claude.com/claude-code).
