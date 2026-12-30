// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// Ready-made looks, and the code that carries yours.
Column {
    id: root
    spacing: 18
    property string said: ""
    readonly property var looks: [
        { name: qsTr("Oxide"), accent: "#3fb8a9", scheme: "dark", wallpaperStyle: "crystal", cornerRadius: 16 },
        { name: qsTr("Ember"), accent: "#f08a4b", scheme: "dark", wallpaperStyle: "terraces", cornerRadius: 10 },
        { name: qsTr("Orchid"), accent: "#b07cf0", scheme: "dark", wallpaperStyle: "glow", cornerRadius: 22 },
        { name: qsTr("Paper"), accent: "#4c9be8", scheme: "light", wallpaperStyle: "crystal", cornerRadius: 16 },
        { name: qsTr("Plain"), accent: "#8f9aa8", scheme: "dark", wallpaperStyle: "plain", cornerRadius: 0 },
        ...Config.distro().looks]
    Card {
        title: qsTr("Looks")
        Item {
            width: parent.width; height: row.height + 30
            Flow {
                id: row
                x: 16; y: 16
                width: parent.width - 32
                spacing: 12
                Repeater {
                    model: root.looks
                    Column {
                        id: look
                        required property var modelData
                        spacing: 8
                        Rectangle {
                            width: 118; height: 60; radius: Math.min((look.modelData.cornerRadius ?? 16), 22)
                            color: (look.modelData.scheme ?? "dark") === "dark" ? "#171c1b" : "#eef2f5"
                            border { width: activeFocus || hover.hovered ? 2 : 1; color: activeFocus || hover.hovered ? Theme.accentText : Theme.line }
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Use the look %1").arg(look.modelData.name)
                            function use() { const v = Object.assign({}, look.modelData); delete v.name; Config.setMany(v, qsTr("Look: %1").arg(look.modelData.name)); }
                            Keys.onReturnPressed: use()
                            Keys.onSpacePressed: use()
                            Rectangle { x: 12; y: 12; width: 46; height: 8; radius: Math.min(4, (look.modelData.cornerRadius ?? 16)); color: look.modelData.accent ?? Theme.accent }
                            Rectangle { x: 12; y: 26; width: 70; height: 6; radius: Math.min(3, (look.modelData.cornerRadius ?? 16)); color: Qt.alpha(look.modelData.accent ?? Theme.accent, 0.4) }
                            Rectangle { anchors { bottom: parent.bottom; bottomMargin: 7; horizontalCenter: parent.horizontalCenter } width: 60; height: 10; radius: Math.min(5, (look.modelData.cornerRadius ?? 16)); color: Qt.alpha(look.modelData.accent ?? Theme.accent, 0.7) }
                            HoverHandler { id: hover }
                            TapHandler { onTapped: parent.use() }
                        }
                        Label { anchors.horizontalCenter: parent.horizontalCenter; text: look.modelData.name; scaleBy: 0.92 }
                    }
                }
            }
        }
    }
    Card {
        title: qsTr("Share your look")
        Item {
            width: parent.width; height: col.height + 32
            Column {
                id: col
                x: 18; y: 16; width: parent.width - 36
                spacing: 12
                Row {
                    spacing: 10
                    Label { height: 36; text: Look.code; font.family: Config.monoFont; scaleBy: 1.25; font.weight: Font.DemiBold }
                    Button { height: 36; text: qsTr("Copy"); icon: "edit-copy"; onClicked: { Launcher.copy(Look.code); root.said = qsTr("Copied"); } }
                }
                Row {
                    spacing: 10
                    Field { id: code; width: 300; height: 36; placeholder: qsTr("Paste somebody else's code"); onAccepted: use.clicked() }
                    Button { id: use; height: 36; text: qsTr("Use it"); enabled: code.text.trim() !== ""; onClicked: { const ok = Look.useCode(code.text.trim()); root.said = ok ? qsTr("Done. Undo takes you back.") : qsTr("That isn't a Bismuth code, or a character is wrong."); if (ok) code.text = ""; } }
                }
                Label { visible: root.said !== ""; text: root.said; soft: true }
                Label { width: parent.width; wrapMode: Text.Wrap; soft: true; scaleBy: 0.9; text: qsTr("A code holds colours, corners, text size, borders, dock and tiling gaps. It never holds files, names or anything private.") }
            }
        }
    }
}
