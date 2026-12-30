// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Column {
    padding: 18
    spacing: 14
    Component.onCompleted: System.watchStats = true
    Component.onDestruction: System.watchStats = false
    component Stat: Column {
        property string name
        property string detail
        property real value
        spacing: 6
        Item { width: 256; height: 18; Label { text: parent.parent.name } Label { anchors.right: parent.right; text: parent.parent.detail; soft: true } }
        Rectangle { width: 256; height: 6; radius: 3; color: Theme.raised; Rectangle { height: 6; radius: 3; color: Theme.accent; width: parent.width * parent.parent.value; Behavior on width { NumberAnimation { duration: Theme.duration } } } }
    }
    Stat { name: qsTr("Processor"); value: System.cpu; detail: Math.round(System.cpu * 100) + "%" }
    Stat { name: qsTr("Memory"); value: System.memory; detail: System.memoryText }
}
