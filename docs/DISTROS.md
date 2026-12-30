# Bismuth in your own operating system

A distribution can put its name on Bismuth, change every default, add pages to Settings, or replace the settings app
altogether, without patching anything. You write one JSON file (more if you like) and put it in a folder called `distro.d`.

| Folder | For |
|---|---|
| `/usr/share/bismuth/distro.d/` | your packages |
| `/etc/bismuth/distro.d/` | the administrator of one computer |
| `~/.config/bismuth/distro.d/` | one person |

Files are read in that order, by name, and later ones win. A file with a mistake is skipped with a line in the log.
There is a complete example in [`docs/examples/distro.d`](examples/distro.d). To try it without installing it:

```bash
BISMUTH_DISTRO_DIRS=$PWD/docs/examples/distro.d bismuth-settings "Example OS"
```

## What a file can hold

Everything is optional.

| Key | What it does |
|---|---|
| `about` | `name`, `version`, `logo` (a picture), `text`, `website` and `support`, shown at the top of Settings → Computer |
| `defaults` | your default for any setting. `bismuth-ctl list` shows them all. "Back to the default" means yours |
| `locked` | settings nobody can change here |
| `hidden` | settings that don't appear |
| `hiddenPages` | whole pages that don't appear, also `KDE` (Computer), `History` and any KDE module such as `kcm_feedback` |
| `looks` | more ready-made looks: a `name` and any settings |
| `pages` | your own pages, below |
| `settingsApp` | a command to run in place of Bismuth's settings app |

Settings that belong to KDE (those with a `store` in [`data/schema.json`](../data/schema.json)) take their defaults from KDE's
own files, so put those in `/etc/xdg`, for example `/etc/xdg/kwinrc`.

## Your own pages

```json
{
    "pages": [{
        "name": "Example OS",
        "icon": "system-software-update",
        "after": "Layout",
        "text": "A line at the top.",
        "settings": [
            { "key": "exampleos.autoUpdate", "type": "bool", "default": true, "group": "Updates",
              "label": "Install updates by itself", "onChange": ["example-updates", "--auto", "%v"] }
        ],
        "actions": [
            { "label": "Look for updates now", "button": "Check", "command": ["example-updates"] }
        ]
    }]
}
```

Your settings behave like Bismuth's: they turn up in search, in Spotlight, in `bismuth-ctl` and in undo.

**Settings** need a `key` and a `type`. Start the key with your system's name and a dot, so it can't clash.

| `type` | Also takes |
|---|---|
| `bool`, `text`, `font`, `icons`, `cursors`, `file`, `folder` | |
| `int` | `min`, `max`, `step`, `unit` |
| `choice` | `options`, `optionLabels` |
| `list` | `options` and `optionLabels`, or neither to let people type |
| `color` | an empty default adds an "Automatic" button |

- `label`, `help`, `group`, `keywords` and `default` do what they say.
- `when` shows a setting only with certain values of another: `{ "exampleos.autoUpdate": [true] }`.
- `store` keeps the value in a KDE-style config file instead of Bismuth's:
  `{ "file": "exampleosrc", "group": "Updates", "key": "Channel" }`. The file is in `~/.config`, or give a full path.
- `onChange` runs a command as the person using the computer, also on undo. In a list, `%v` is the new value. A string goes to
  `sh`, where the value is `$1`.

**Actions** are buttons that run a `command`. With `"admin": true` it runs through `pkexec`, which asks for the password.

**`qml`** is a QML file of your own, shown on the page. Paths may be relative to the JSON file. `import org.bismuth` gives you
`Theme`, `Button`, `Switch`, `Slider`, `Field`, `Label`, `Icon`, and your settings as `Config["exampleos.autoUpdate"]`.

## Your own settings app

```json
{ "settingsApp": ["example-settings"] }
```

Super+I, the dock, the control centre and Spotlight then open yours. The page or setting that was asked for comes as the last
argument. If the program isn't installed, Bismuth's opens. Yours can read and change everything through `bismuth-ctl get` and
`bismuth-ctl set`, or in QML with `import org.bismuth` and `Config`.

KDE settings modules (KCMs) that you install appear in Settings → Computer by themselves.
