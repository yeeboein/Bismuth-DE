// SPDX-License-Identifier: GPL-3.0-or-later
// Any QML works here. org.bismuth gives you the theme, the controls and Config; the settings app's own cards and rows
// are in /usr/share/bismuth/settings.
import QtQuick
import org.bismuth

Rectangle {
    height: 84
    radius: Theme.radius
    color: Theme.surface
    border { width: 1; color: Theme.line }
    Icon { id: pic; x: 18; anchors.verticalCenter: parent.verticalCenter; size: 40; source: "security-high" }
    Column {
        anchors { left: pic.right; leftMargin: 16; verticalCenter: parent.verticalCenter }
        Label { text: "Your system is up to date"; font.weight: Font.DemiBold }
        Label { text: Config["exampleos.autoUpdate"] ? "Updates install by themselves" : "You install updates yourself"; soft: true }
    }
    Button { anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter } text: "Details"; onClicked: Launcher.open("https://example.org") }
}
