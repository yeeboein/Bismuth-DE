// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// A row in a list of networks, devices or outputs.
Rectangle {
    id: root
    property string icon
    property string text
    property string detail
    property bool on: false
    signal clicked
    width: parent?.width ?? 100
    height: Theme.row + 8
    radius: Theme.inner(14)
    color: area.containsMouse ? Theme.hover : on ? Theme.raised : "transparent"
    activeFocusOnTab: true
    Accessible.role: Accessible.ListItem
    Accessible.name: text + (detail ? ", " + detail : "")
    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()
    Icon { id: pic; x: 12; anchors.verticalCenter: parent.verticalCenter; source: root.icon; mono: true; color: root.on ? Theme.accentText : Theme.text; size: 22 }
    Label { anchors { left: pic.right; leftMargin: 12; right: note.left; rightMargin: 8; verticalCenter: parent.verticalCenter } text: root.text; font.weight: root.on ? Font.DemiBold : Font.Normal }
    Label { id: note; anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter } text: root.detail; soft: true; scaleBy: 0.9 }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: root.clicked() }
    FocusRing { }
}
