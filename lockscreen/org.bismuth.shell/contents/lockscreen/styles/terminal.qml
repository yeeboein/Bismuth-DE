// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import ".."

FocusScope {
    id: root
    property var lock
    readonly property string mono: Config.monoFont || "monospace"
    component Line: Label { font.family: root.mono; scaleBy: 1.4 }
    Panel {
        anchors.centerIn: parent
        width: Math.min(760, parent.width - 80)
        height: lines.height + 64
        Column {
            id: lines
            x: 32; y: 32
            width: parent.width - 64
            spacing: 6
            Line { text: "$ date"; color: Theme.accentText }
            Line { text: (root.lock?.day ?? "") + " " + (root.lock?.time ?? "") }
            Line { text: "$ whoami"; color: Theme.accentText }
            Line { text: root.lock?.user ?? "" }
            Line { visible: Config.lockMessage !== ""; text: "# " + Config.lockMessage; soft: true }
            Row {
                spacing: 10
                Line { text: root.lock?.busy ? "checking…" : "password:"; color: Theme.accentText }
                TextInput {
                    id: input
                    focus: true
                    width: 380
                    echoMode: TextInput.Password
                    passwordCharacter: "*"
                    color: Theme.text
                    font { family: root.mono; pointSize: Theme.size * 1.4 }
                    onAccepted: root.lock.unlock(text)
                    Accessible.name: qsTr("Password")
                }
            }
            Line { text: root.lock?.error ?? ""; color: Theme.bad }
        }
    }
    Connections { target: root.lock ?? null; function onClear() { input.text = ""; } }
    Component.onCompleted: input.forceActiveFocus()
}
