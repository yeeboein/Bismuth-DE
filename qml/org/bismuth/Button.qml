// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Rectangle {
    id: root
    property string text
    property string icon
    property bool primary: false
    property bool flat: false
    property bool danger: false
    property string tip: text
    property int iconSize: Math.round(Theme.size * 1.8)
    signal clicked
    signal rightClicked

    implicitHeight: Theme.row - 4
    implicitWidth: text ? content.implicitWidth + 28 : implicitHeight
    radius: Theme.radiusInner
    activeFocusOnTab: enabled
    opacity: enabled ? 1 : 0.45
    readonly property color ink: primary ? Theme.onAccent : danger ? Theme.bad : Theme.text
    color: primary ? (mouse.containsMouse ? Qt.lighter(Theme.accent, 1.08) : Theme.accent)
         : mouse.pressed ? Theme.line : mouse.containsMouse ? Theme.hover : flat ? "transparent" : Theme.raised
    Behavior on color { ColorAnimation { duration: Theme.duration / 2 } }

    Accessible.role: Accessible.Button
    Accessible.name: tip
    Accessible.onPressAction: clicked()
    Keys.onSpacePressed: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    Keys.onMenuPressed: rightClicked()

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 8
        Icon {
            visible: root.icon !== ""
            source: root.icon
            size: root.iconSize
            mono: true
            color: root.ink
            anchors.verticalCenter: parent.verticalCenter
        }
        Label {
            visible: root.text !== ""
            text: root.text
            color: root.ink
            font.weight: root.primary ? Font.DemiBold : Font.Normal
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: e => e.button === Qt.RightButton ? root.rightClicked() : root.clicked()
    }
    FocusRing { }
}
