// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Rectangle {
    id: root
    property bool checked: false
    property string name
    signal toggled(bool on)
    implicitWidth: 44
    implicitHeight: 26
    radius: Math.min(13, Theme.radius)
    color: checked ? Theme.accent : Theme.raised
    border { width: checked ? 0 : 1; color: Theme.line }
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: name
    Accessible.checked: checked
    Keys.onSpacePressed: toggled(!checked)
    Keys.onReturnPressed: toggled(!checked)
    Behavior on color { ColorAnimation { duration: Theme.duration } }
    Rectangle {
        width: 18; height: 18; y: 4
        radius: Math.max(0, parent.radius - 4)
        x: root.checked ? parent.width - 22 : 4
        color: root.checked ? Theme.onAccent : Theme.soft
        Behavior on x { NumberAnimation { duration: Theme.duration; easing.type: Theme.easing } }
    }
    TapHandler { onTapped: root.toggled(!root.checked) }
    FocusRing { }
}
