# Building

Bismuth needs KDE Plasma 6 (written and tested against 6.6), Qt 6.6 or newer and KDE Frameworks 6.

Arch: `packaging/arch/PKGBUILD` lists everything. Ubuntu 26.04 or newer, for the build itself:

```bash
sudo apt install build-essential cmake ninja-build extra-cmake-modules qt6-base-dev qt6-declarative-dev libkf6config-dev libkf6coreaddons-dev libkf6globalaccel-dev libkf6service-dev libkf6kio-dev libkf6windowsystem-dev libkdecorations3-dev
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr && cmake --build build && ctest --test-dir build
```

The prefix has to be `/usr`: the login screen, KWin and polkit only look there.

## Trying changes

- `BISMUTH_QML=/path/to/shell.qml bismuth-shell` runs a shell from anywhere.
- `BISMUTH_NO_APPLY=1` keeps it from touching KDE's settings.
- A copy of the shell in `~/.config/bismuth/shell/` is used instead of the installed one. If it doesn't load, the installed one is.

## Where things are

| Folder | What |
| --- | --- |
| `src/core` | Settings (also the ones in KDE's files), what your OS adds, looks, projects, search, wallpapers |
| `src/shell`, `qml/shell` | Dock, control centre, Spotlight, desktop, and Plasma's shell in the KDE layout |
| `src/settings`, `qml/settings` | The settings app |
| `src/decoration` | Window borders and title bars |
| `kwin` | Tiling, projects, gestures and Snap Assist, running inside KWin |
| `lockscreen`, `login` | Lock, login (SDDM) and boot (Plymouth) screens |
| `session` | Starting a session |
| `data/schema.json` | Every setting: the settings app, `bismuth-ctl` and undo all come from it |
