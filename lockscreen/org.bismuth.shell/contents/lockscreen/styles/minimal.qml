// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import ".."

// Only the time, until you start typing.
FocusScope {
    id: root
    property var lock
    readonly property bool typing: password.field.text !== "" || (lock?.error ?? "") !== ""
    Column {
        anchors.centerIn: parent
        spacing: 20
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: root.lock?.time ?? ""; font.pointSize: 0.1 + Config.lockClockSize * 0.75; font.weight: Font.Light }
        Password {
            id: password
            focus: true
            anchors.horizontalCenter: parent.horizontalCenter
            lock: root.lock
            opacity: root.typing ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.duration } }
        }
    }
}
