// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// Says why the settings below have no effect right now, with a button that changes that.
Rectangle {
    id: root
    property string text
    property string button
    signal clicked
    width: parent?.width ?? 0
    height: Math.max(words.height, press.height) + 24
    radius: Theme.radius
    color: Qt.alpha(Theme.accent, 0.16)
    border { width: 1; color: Qt.alpha(Theme.accentText, 0.5) }
    Label { id: words; x: 18; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 36 - (press.visible ? press.width + 16 : 0); text: root.text; wrapMode: Text.Wrap }
    Button { id: press; visible: root.button !== ""; anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter } text: root.button; onClicked: root.clicked() }
}
