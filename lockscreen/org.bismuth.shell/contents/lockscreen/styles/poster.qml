// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import ".."

// The hours over the minutes, as big as the screen allows.
FocusScope {
    id: root
    property var lock
    readonly property real big: Math.min(height * 0.42, width * 0.3) * Config.lockClockSize / 96
    readonly property var parts: (lock?.time ?? "00:00").split(/[: ]/)
    Column {
        anchors { left: parent.left; leftMargin: parent.width * 0.07; verticalCenter: parent.verticalCenter }
        spacing: -root.big * 0.24
        Label { text: root.parts[0].padStart(2, "0"); font.pointSize: 0.1 + root.big * 0.75; font.weight: Font.Black; color: Theme.accent }
        Label { text: root.parts[1]; font.pointSize: 0.1 + root.big * 0.75; font.weight: Font.Black }
    }
    Column {
        anchors { right: parent.right; rightMargin: parent.width * 0.08; verticalCenter: parent.verticalCenter }
        spacing: 14
        Label { text: root.lock?.day ?? ""; scaleBy: 2.2; font.weight: Font.DemiBold }
        Label { text: root.lock?.message || qsTr("Hello, %1").arg(root.lock?.user ?? ""); soft: true; scaleBy: 1.4 }
        Item { width: 1; height: 10 }
        Password { focus: true; lock: root.lock; width: 320 }
        Loader { active: Config.lockMedia; source: "../Media.qml" }
    }
}
