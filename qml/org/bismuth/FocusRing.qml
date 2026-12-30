// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Shown around whatever the keyboard is on.
Rectangle {
    property Item around: parent
    property bool on: around.activeFocus
    anchors.fill: around
    anchors.margins: -2
    radius: (around.radius ?? Theme.radiusInner) + 2
    color: "transparent"
    border { width: 2; color: Theme.accentText }
    visible: on
    z: 10
}
