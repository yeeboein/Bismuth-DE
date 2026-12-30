// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import ".."

FocusScope {
    id: root
    property var lock
    Column {
        anchors { left: parent.left; bottom: parent.bottom; margins: Math.round(parent.height * 0.07) }
        spacing: 6
        Label { text: root.lock?.time ?? ""; font.pointSize: 0.1 + Config.lockClockSize * 0.75; font.weight: Font.DemiBold }
        Label { text: root.lock?.day ?? ""; scaleBy: 1.7 }
        Label { text: root.lock?.message ?? ""; visible: text !== ""; soft: true; scaleBy: 1.2 }
        Item { width: 1; height: 18 }
        Row {
            spacing: 16
            Avatar { width: 64; height: 64; picture: root.lock?.picture ?? ""; name: root.lock?.user ?? "" }
            Password { focus: true; lock: root.lock; y: 8 }
        }
    }
    Loader { active: Config.lockMedia; source: "../Media.qml"; anchors { right: parent.right; bottom: parent.bottom; margins: Math.round(parent.height * 0.07) } }
}
