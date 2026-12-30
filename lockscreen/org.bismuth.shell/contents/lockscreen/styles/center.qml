// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import ".."

FocusScope {
    id: root
    property var lock
    Column {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: parent.height * 0.13 }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: root.lock?.day ?? ""; scaleBy: 1.7 }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: root.lock?.time ?? ""; font.pointSize: 0.1 + Config.lockClockSize * 0.75; font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: root.lock?.message ?? ""; soft: true; scaleBy: 1.3 }
    }
    Column {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: parent.height * 0.1 }
        spacing: 14
        Avatar { anchors.horizontalCenter: parent.horizontalCenter; picture: root.lock?.picture ?? ""; name: root.lock?.user ?? "" }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: root.lock?.user ?? ""; scaleBy: 1.3; font.weight: Font.DemiBold }
        Password { focus: true; anchors.horizontalCenter: parent.horizontalCenter; lock: root.lock }
    }
    Loader { active: Config.lockMedia; source: "../Media.qml"; anchors { right: parent.right; bottom: parent.bottom; margins: 32 } }
}
