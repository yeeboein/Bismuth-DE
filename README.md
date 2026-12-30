# Bismuth

A calm, very customisable Linux desktop on KDE's window engine. Bismuth keeps KWin and KDE's apps, and replaces the panel, menus, notifications, settings, lock screen and login screen with its own.

![The desktop](docs/screenshots/desktop.png)

> **Early version.** It has been tested in a nested KWin session with software graphics, not yet on real hardware.
> Install it next to Plasma, which stays available on the login screen. [What hasn't been tested](#not-tested-yet) is listed below.

| | |
| --- | --- |
| ![Spotlight](docs/screenshots/spotlight.png) | ![Control centre](docs/screenshots/control-centre.png) |
| ![A project](docs/screenshots/project.png) | ![Tiling](docs/screenshots/tiling.png) |
| ![Settings](docs/screenshots/settings.png) | ![The same desktop, light and red](docs/screenshots/light.png) |
| ![Lock screen](docs/screenshots/lock.png) | ![Login screen](docs/screenshots/login.png) |

## What you get

- **Dock**: floating and centred, with icons that grow under the pointer. It moves out of the way of windows.
- **Pill**: the time, and only when they matter: music, calls, timers, volume, notifications, microphone and camera.
- **Spotlight**: one key for apps, files, settings, sums, units, emoji, commands and projects, plus everything KDE's search knows.
- **Control centre**: Wi-Fi, Bluetooth, sound, brightness, Focus mode, music and notifications in one panel.
- **Projects**: save a workspace as "my game", and its editor, terminals and dev server come back where they were. Only dev servers, watchers and editors are started again by themselves; any other command is shown, not run.
- **Tiling**: <kbd>Super</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd>, for the workspace you're on. The same keys put windows back.
- **One look**: a single accent colours apps, icons, terminal, login and boot screens. A whole look fits in a code like `BI-2FXR-N48C-G430-CC58-0GH2-R3A`.
- **One settings app**: 96 settings with search, and undo for every change. KDE's own pages open from it too, but undo doesn't cover those.
- **Lock screens**: five, or [write your own](docs/LOCKSCREENS.md).
- No accounts, tracking or ads. Weather is off until you turn it on.

## Install

Arch and Arch-based:

```bash
git clone https://github.com/yeeboein/Bismuth-DE && cd Bismuth-DE && ./install.sh
```

Then log out and choose **Bismuth** on the login screen. For other systems see [docs/BUILDING.md](docs/BUILDING.md).

To remove it and put your KDE settings back:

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

If you already use Plasma, it may keep <kbd>Super</kbd>+<kbd>.</kbd> and <kbd>Super</kbd>+<kbd>I</kbd> for itself. Change them under Settings, Computer, Shortcuts.

From a terminal, `bismuth-ctl` can do everything the settings app can. Run it on its own to see how.

## Not tested yet

- Blur, rounded window corners and shadows, Snap Assist and the overview: they need a graphics card.
- Touchpad swipes, Wi-Fi and Bluetooth pages with real devices, brightness and battery.
- A full login through SDDM and systemd, the boot screen, and the Arch package.
- The goal of about 500 MB of memory after login. Only the shell has been measured, without a graphics card.

## Licence

GPL-3.0-or-later. See [CREDITS.md](CREDITS.md) for the work Bismuth builds on.
