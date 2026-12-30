# Bismuth

A calm, very customisable Linux desktop on KDE's window engine. Use it with a dock, or make it look exactly like KDE Plasma. Either way you get Spotlight, Hyprland-style tiling, projects, and one settings app for everything.

![The desktop](docs/screenshots/desktop.png)

> **Early version.** It has been tested in a nested KWin session with software graphics, not yet on real hardware.
> Install it next to Plasma, which stays available on the login screen. [What hasn't been tested](#not-tested-yet) is listed below.

| | |
| --- | --- |
| ![The KDE layout](docs/screenshots/kde.png) | ![Spotlight and tiling in the KDE layout](docs/screenshots/kde-tiling.png) |
| ![Spotlight](docs/screenshots/spotlight.png) | ![Control centre](docs/screenshots/control-centre.png) |
| ![Tiling](docs/screenshots/tiling.png) | ![Notification](docs/screenshots/notification.png) |
| ![Choosing a layout](docs/screenshots/layout.png) | ![Borders and title bars](docs/screenshots/borders.png) |
| ![Light, red, with the dock as a bar](docs/screenshots/light.png) | ![A page added by an operating system](docs/screenshots/distro.png) |
| ![Lock screen](docs/screenshots/lock.png) | ![Login screen](docs/screenshots/login.png) |

## What you get

- **Two layouts**, switched live in Settings or with <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>K</kbd>. Your apps stay open.
  - **Dock**: floating and centred, or a full-width bar, on any edge, with icons that grow under the pointer. The clock, tray and status sit at its end.
  - **KDE**: Plasma itself, not a copy: its panel, start menu, tray, widgets, edit mode, theme, window borders and lock screen.
- **Spotlight**: one key for apps, files, settings, sums, units, emoji, commands and projects, plus everything KDE's search knows.
- **Control centre**: Wi-Fi, Bluetooth, sound, brightness, Focus mode, music and notifications in one panel.
- **Projects**: save a workspace as "my game", and its editor, terminals and dev server come back where they were. Only dev servers, watchers and editors are started again by themselves; any other command is shown, not run.
- **Tiling**: <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd>, for the workspace you're on, or always. Five layouts, gaps, borders, master size and windows that never tile.
- **One look**: a single accent colours apps, icons, terminal, login and boot screens. A whole look fits in a code like `BI-4FXR-N488-S0C6-0RRA-G0R0-02GG-M5J`.
- **One settings app**: 241 settings with search, and undo for every change: colours, borders, title bars, buttons, shadows, window effects, dock, clock, notifications, terminal, tiling, lock screen and more. All of KDE's own pages open from it too, but undo doesn't cover those.
- **For makers of operating systems**: your own settings pages, defaults, looks and name from one file, or your own settings app. See [docs/DISTROS.md](docs/DISTROS.md).
- **Lock screens**: five, or [write your own](docs/LOCKSCREENS.md).
- No accounts, tracking or ads. Weather is off until you turn it on.

## Install

Arch and Arch-based:

```bash
git clone https://github.com/yeeboein/Bismuth-DE && cd Bismuth-DE && ./install.sh
```

Then log out and choose **Bismuth** on the login screen. For other systems see [docs/BUILDING.md](docs/BUILDING.md).

Bismuth and Plasma share KDE's settings, so Plasma will wear Bismuth's look and keys too. To use Plasma as it was, run this first; Bismuth sets itself up again the next time you choose it:

```bash
bismuth-ctl restore-kde
```

To remove Bismuth and put your KDE settings back:

```bash
./uninstall.sh
```

## Keys

| Keys | |
| --- | --- |
| <kbd>Super</kbd> or <kbd>Super</kbd>+<kbd>Space</kbd> | Spotlight |
| <kbd>Super</kbd>+<kbd>A</kbd> | Control centre |
| <kbd>Super</kbd>+<kbd>B</kbd> | Move to the dock |
| <kbd>Super</kbd>+<kbd>1</kbd> to <kbd>9</kbd> | Open a dock item |
| <kbd>Super</kbd>+<kbd>O</kbd> | Projects |
| <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>O</kbd> | Save this workspace as a project |
| <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd> | Tiling on or off for this workspace |
| <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>Space</kbd> | Float or tile one window |
| <kbd>Super</kbd>+<kbd>V</kbd> / <kbd>.</kbd> | Clipboard history / emoji |
| <kbd>Super</kbd>+<kbd>N</kbd> | Focus mode |
| <kbd>Super</kbd>+<kbd>I</kbd> | Settings |
| <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>K</kbd> | Dock layout or KDE layout |

In the KDE layout, <kbd>Super</kbd> opens KDE's start menu and KDE keeps its own keys; Spotlight is <kbd>Super</kbd>+<kbd>Space</kbd>.

If you already use Plasma, it may keep <kbd>Super</kbd>+<kbd>.</kbd> and <kbd>Super</kbd>+<kbd>I</kbd> for itself. Change them under Settings, Computer, Shortcuts.

From a terminal, `bismuth-ctl` can do everything the settings app can. Run it on its own to see how.

## Not tested yet

- Blur, rounded window corners and shadows, Snap Assist and the overview: they need a graphics card.
- Touchpad swipes, Wi-Fi and Bluetooth pages with real devices, brightness and battery.
- A full login through SDDM and systemd, the boot screen, and the Arch package.
- The goal of about 500 MB of memory after login. Only the shell has been measured, without a graphics card.

## Licence

GPL-3.0-or-later. See [CREDITS.md](CREDITS.md) for the work Bismuth builds on.
