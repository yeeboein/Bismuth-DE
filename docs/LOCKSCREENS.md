# Your own lock screen, widgets and shell

## Lock screens

Five come with Bismuth: `center`, `corner`, `poster`, `minimal` and `terminal`. To make your own, create
`~/.local/share/bismuth/lockscreens/NAME/main.qml`, then:

```bash
bismuth-ctl set lockCustom NAME
```

```bash
bismuth-ctl set lockStyle custom
```

The smallest one that works:

```qml
import QtQuick
import org.bismuth

Item {
    id: root
    property var lock        // filled in for you

    Column {
        anchors.centerIn: parent
        spacing: 20
        Label { text: root.lock?.time ?? ""; font.pointSize: Config.lockClockSize }
        TextInput {
            focus: true
            width: 300
            color: Theme.text
            echoMode: TextInput.Password
            onAccepted: { root.lock.unlock(text); text = ""; }
        }
        Label { text: root.lock?.error ?? ""; color: Theme.bad }
    }
}
```

`lock` has:

| | |
| --- | --- |
| `time`, `day`, `now` | The clock, as text and as a date |
| `user`, `picture` | Who is locked, and their picture (may be empty) |
| `message` | Your message from Settings |
| `error`, `busy` | What went wrong, and whether a password is being checked |
| `awake` | Someone touched a key or the mouse recently |
| `unlock(password)`, `sleep()` | |
| `wrong`, `clear` | Signals: the password was wrong; empty the box |

Try it without locking anything. It closes after 20 seconds, or when you type your password:

```bash
timeout 20 $(find /usr/lib /usr/libexec -name kscreenlocker_greet 2>/dev/null | head -1) --testing
```

KDE's own locker does the locking and the password check. If your file has an error, the `center` style is used, so you can't lock yourself out.

A lock screen is a program that sees your password. Only use one from somebody you trust.

## Widgets

Put a QML file in `~/.local/share/bismuth/widgets/NAME.qml` and it appears when you arrange widgets. Give it an `implicitWidth` and `implicitHeight`.
The ones in `qml/shell/widgets` are short enough to copy from.
