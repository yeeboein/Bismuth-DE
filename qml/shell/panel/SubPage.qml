// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

FocusScope {
    id: root
    property string title
    property real maximum: 700
    property alias extra: extras.data
    default property alias content: column.data
    signal back
    signal done
    implicitHeight: Math.min(maximum, 52 + column.implicitHeight)
    Row {
        id: head
        spacing: 8
        Button { id: arrow; focus: true; flat: true; icon: "go-previous"; tip: qsTr("Back"); onClicked: root.back() }
        Label { height: arrow.height; text: root.title; font.weight: Font.DemiBold; scaleBy: 1.15 }
    }
    Row { id: extras; anchors { right: parent.right; verticalCenter: head.verticalCenter } spacing: 8 }
    Flickable {
        anchors { fill: parent; topMargin: 52 }
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column { id: column; width: parent.width; spacing: 4 }
    }
}
