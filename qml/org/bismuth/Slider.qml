// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// value goes from 0 to 1. moved() is the user, never the program.
Item {
    id: root
    property real value: 0
    property real step: 0.05
    property string icon
    property string name
    property bool thick: false   // the control centre's fat ones, with the icon inside
    signal moved(real value)
    signal iconClicked

    implicitHeight: thick ? Theme.row : 24
    implicitWidth: 160
    activeFocusOnTab: enabled
    opacity: enabled ? 1 : 0.45
    property alias radius: track.radius

    Accessible.role: Accessible.Slider
    Accessible.name: name
    Keys.onLeftPressed: moved(Math.max(0, value - step))
    Keys.onRightPressed: moved(Math.min(1, value + step))

    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: root.thick ? parent.height : 6
        radius: root.thick ? Theme.radiusInner : 3
        color: Theme.raised
        clip: true
        Rectangle {
            readonly property real start: root.thick && root.icon ? root.height : 0
            width: start + (parent.width - start) * Math.min(1, root.value)
            height: parent.height
            radius: parent.radius
            color: root.thick ? Qt.alpha(Theme.accent, 0.9) : Theme.accent
        }
    }
    Rectangle {
        visible: !root.thick
        x: Math.min(1, root.value) * (root.width - width)
        anchors.verticalCenter: parent.verticalCenter
        width: 16; height: 16; radius: 8
        color: Theme.text
    }
    MouseArea {
        anchors.fill: parent
        anchors.leftMargin: root.thick && root.icon ? root.height : 0
        preventStealing: true
        function go(x) { root.moved(Math.max(0, Math.min(1, x / width))); }
        onPressed: e => go(e.x)
        onPositionChanged: e => go(e.x)
        onWheel: w => root.moved(Math.max(0, Math.min(1, root.value + (w.angleDelta.y > 0 ? root.step : -root.step))))
    }
    Item {
        visible: root.thick && root.icon !== ""
        width: root.height; height: root.height
        Icon { anchors.centerIn: parent; source: root.icon; mono: true; color: Theme.onAccent; size: 20 }
        TapHandler { onTapped: root.iconClicked() }
    }
    FocusRing { }
}
