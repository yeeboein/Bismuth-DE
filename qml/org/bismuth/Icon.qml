// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.kirigami.primitives as Primitives

// A themed icon name, a picture address, or "emoji:🎉".
Item {
    id: root
    property var source
    property color color: Theme.text
    property bool mono: false   // draw it in one colour
    property int size: 22
    implicitWidth: size
    implicitHeight: size
    readonly property bool emoji: typeof source === "string" && source.startsWith("emoji:")

    Primitives.Icon {
        anchors.fill: parent
        visible: !root.emoji
        source: root.emoji || !Theme.freshIcons ? "" : root.source
        fallback: "application-x-executable"
        isMask: root.mono
        color: root.mono ? root.color : "transparent"
        roundToIconSize: false
        animated: false
    }
    Text {
        anchors.centerIn: parent
        visible: root.emoji
        text: root.emoji ? root.source.slice(6) : ""
        font.pixelSize: root.height * 0.82
        font.family: "Noto Color Emoji"
    }
}
