// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Column {
    id: root
    spacing: 18
    property string said: ""
    Connections { target: Applier; function onSystemDone(ok, message) { root.said = message; } }
    Row { spacing: 8; Button { text: qsTr("Try the lock screen"); icon: "system-lock-screen"; onClicked: System.testLockScreen() } }
    Card {
        title: qsTr("Login and boot screens")
        Item {
            width: parent.width; height: col.height + 32
            Column {
                id: col
                x: 18; y: 16; width: parent.width - 36
                spacing: 12
                Label { width: parent.width; wrapMode: Text.Wrap; text: qsTr("These run before you log in, so they can't follow your settings by themselves. This copies your colours, corners and wallpaper to them and asks for your password.") }
                Button { text: qsTr("Use my look there too"); primary: true; onClicked: { root.said = qsTr("Working on it…"); Applier.applySystem(); } }
                Label { width: parent.width; wrapMode: Text.Wrap; visible: text !== ""; soft: true; text: root.said }
            }
        }
    }
}
