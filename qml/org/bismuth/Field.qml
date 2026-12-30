// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Rectangle {
    id: root
    property alias text: input.text
    property alias input: input
    property string placeholder
    property string icon
    property bool secret: false
    signal accepted
    signal edited(string text)
    implicitHeight: Theme.row - 2
    implicitWidth: 220
    radius: Theme.radiusInner
    color: Theme.raised
    border { width: input.activeFocus ? 2 : 1; color: input.activeFocus ? Theme.accentText : Theme.line }
    onActiveFocusChanged: if (activeFocus) input.forceActiveFocus()
    Icon {
        id: pic
        visible: root.icon !== ""
        source: root.icon; mono: true; color: Theme.soft; size: 18
        x: 10; anchors.verticalCenter: parent.verticalCenter
    }
    TextInput {
        id: input
        anchors { fill: parent; leftMargin: pic.visible ? 36 : 12; rightMargin: 12 }
        verticalAlignment: TextInput.AlignVCenter
        color: Theme.text
        font.family: Theme.font
        font.pointSize: Theme.size
        selectionColor: Theme.accent
        selectedTextColor: Theme.onAccent
        selectByMouse: true
        activeFocusOnTab: true
        clip: true
        echoMode: root.secret ? TextInput.Password : TextInput.Normal
        Accessible.name: root.placeholder
        onAccepted: root.accepted()
        onTextEdited: root.edited(text)
    }
    Label {
        anchors { fill: input }
        visible: input.text === ""
        text: root.placeholder
        soft: true
    }
}
