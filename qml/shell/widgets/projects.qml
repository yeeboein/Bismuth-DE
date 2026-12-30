// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Column {
    id: root
    padding: 14
    property var all: Projects.list()
    Connections { target: Projects; function onChanged() { root.all = Projects.list(); } }
    Label { leftPadding: 6; height: 30; text: qsTr("Projects"); font.weight: Font.DemiBold; scaleBy: 1.1 }
    Repeater {
        model: root.all.slice(0, 5)
        Rectangle {
            required property var modelData
            width: 250; height: 38; radius: Theme.inner(14); color: area.containsMouse ? Theme.hover : "transparent"
            Icon { x: 8; anchors.verticalCenter: parent.verticalCenter; source: "folder-development"; size: 22 }
            Label { x: 40; width: 200; anchors.verticalCenter: parent.verticalCenter; text: parent.modelData.name; color: parent.modelData.open ? Theme.accentText : Theme.text }
            MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: Projects.open(parent.modelData.id) }
        }
    }
}
