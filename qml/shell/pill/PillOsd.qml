// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Item {
    id: root
    property var osd
    property var shown: ({ icon: "", percent: -1, text: "" })   // keeps its words while it fades
    onOsdChanged: if (osd) shown = osd
    readonly property bool level: shown.percent >= 0
    implicitHeight: Config.pillHeight + 6
    implicitWidth: level ? 280 : words.implicitWidth + 44
    Row {
        visible: !root.level
        id: words
        anchors.centerIn: parent
        spacing: 10
        Icon { visible: !!root.shown.icon; source: root.shown.icon; mono: true; size: 18; anchors.verticalCenter: parent.verticalCenter }
        Label { text: root.shown.text; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, 420) }
    }
    Icon { id: pic; visible: root.level; x: 16; anchors.verticalCenter: parent.verticalCenter; source: root.shown.icon; mono: true; size: 18 }
    Rectangle {
        visible: root.level
        anchors { left: pic.right; leftMargin: 12; right: number.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
        height: 6; radius: 3; color: Theme.hover
        Rectangle {
            width: parent.width * Math.min(1, root.shown.percent / 100); height: 6; radius: 3; color: Theme.accent
            Behavior on width { NumberAnimation { duration: Theme.duration / 2 } }
        }
    }
    Label { id: number; visible: root.level; anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } width: 30; horizontalAlignment: Text.AlignRight; text: root.shown.percent; font.features: ({ "tnum": 1 }) }
    Accessible.role: Accessible.StatusBar
    Accessible.name: shown.text || shown.percent + "%"
}
