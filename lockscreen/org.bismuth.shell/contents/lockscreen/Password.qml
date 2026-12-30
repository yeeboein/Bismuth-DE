// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// The password box every style shares. "lock" comes from LockScreen.qml.
FocusScope {
    id: root
    property var lock
    property alias field: field
    implicitWidth: 300
    implicitHeight: Theme.row + 34
    Field {
        id: field
        width: parent.width
        focus: true
        secret: true
        placeholder: root.lock?.busy ? qsTr("Checking…") : qsTr("Password")
        input.readOnly: root.lock?.busy ?? false
        input.rightPadding: 40
        color: Qt.alpha(Theme.raised, 0.85)
        onAccepted: root.lock.unlock(text)
        input.onVisibleChanged: input.forceActiveFocus()
        Button {
            anchors { right: parent.right; rightMargin: 3; verticalCenter: parent.verticalCenter }
            width: height; height: parent.height - 6
            radius: Theme.inner(3)
            primary: field.text !== ""
            flat: true
            icon: "go-next"
            tip: qsTr("Unlock")
            onClicked: root.lock.unlock(field.text)
        }
    }
    Label {
        anchors { top: field.bottom; topMargin: 8; horizontalCenter: parent.horizontalCenter }
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: root.lock?.error ?? ""
        color: Theme.bad
        Accessible.role: Accessible.AlertMessage
    }
    Connections {
        target: root.lock ?? null
        function onClear() { field.text = ""; }
        function onWrong() { if (Theme.duration) shake.restart(); }
    }
    SequentialAnimation {
        id: shake
        loops: 2
        NumberAnimation { target: field; property: "x"; to: 9; duration: 45 }
        NumberAnimation { target: field; property: "x"; to: -9; duration: 90 }
        NumberAnimation { target: field; property: "x"; to: 0; duration: 45 }
    }
    Component.onCompleted: field.input.forceActiveFocus()
}
