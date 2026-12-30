// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// The two desktops Bismuth can be. Changing it takes a second and closes nothing.
Card {
    id: root
    title: qsTr("Layout")
    Item {
        width: parent.width; height: row.height + 36
        Flow {
            id: row
            x: 18; y: 18
            width: parent.width - 36
            spacing: 18
            Repeater {
                model: [
                    { id: "dock", name: qsTr("Dock"), text: qsTr("Bismuth's own: a dock with the clock at its end, a control centre, and a clean desktop.") },
                    { id: "kde", name: qsTr("KDE"), text: qsTr("Plasma itself, with its panel, start menu, tray, widgets and edit mode. Spotlight, tiling and projects keep working.") }]
                Rectangle {
                    id: choice
                    required property var modelData
                    readonly property bool on: Config.layout === modelData.id
                    readonly property bool kde: modelData.id === "kde"
                    width: Math.min(320, (row.width - 18) / 2)
                    height: words.y + words.height + 14
                    radius: Theme.radiusInner
                    color: hover.hovered ? Theme.hover : Theme.raised
                    border { width: on ? 3 : 1; color: on ? Theme.accentText : Theme.line }
                    activeFocusOnTab: true
                    enabled: !Config.isLocked("layout")
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.name + ". " + modelData.text
                    Accessible.checked: on
                    function use() { if (!on) Config.setMany(Look.layoutSettings(modelData.id), qsTr("Layout: %1").arg(modelData.name)); }
                    Keys.onReturnPressed: use()
                    Keys.onSpacePressed: use()
                    HoverHandler { id: hover }
                    TapHandler { onTapped: choice.use() }
                    Rectangle {   // a small picture of it
                        id: screen
                        x: 14; y: 14; width: parent.width - 28; height: width * 0.5
                        radius: 6; clip: true
                        color: Qt.tint(Theme.bg, Qt.alpha(Theme.accent, 0.25))
                        Rectangle { x: parent.width * 0.24; y: parent.height * 0.16; width: parent.width * 0.5; height: parent.height * 0.5; radius: choice.kde ? 2 : 6; color: Theme.surface; border { width: 1; color: Theme.line } }
                        Rectangle {
                            width: choice.kde ? parent.width : parent.width * 0.56; height: parent.height * (choice.kde ? 0.1 : 0.14)
                            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: choice.kde ? 0 : 6 }
                            radius: choice.kde ? 0 : 6
                            color: Theme.bg
                            Row {
                                x: 6; spacing: 4; anchors.verticalCenter: parent.verticalCenter
                                Repeater { model: choice.kde ? 4 : 6; Rectangle { required property int index; width: screen.height * (choice.kde ? 0.06 : 0.09); height: width; radius: choice.kde ? 1 : 3; color: index ? Theme.soft : Theme.accent } }
                            }
                            Rectangle { anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } width: screen.width * 0.09; height: 4; radius: 2; color: Theme.text }
                        }
                    }
                    Label { id: name; x: 14; y: screen.y + screen.height + 10; text: choice.modelData.name; font.weight: Font.DemiBold; scaleBy: 1.1 }
                    Label { id: words; x: 14; y: name.y + name.height + 2; width: parent.width - 28; text: choice.modelData.text; soft: true; scaleBy: 0.9; wrapMode: Text.Wrap }
                    FocusRing { }
                }
            }
        }
    }
}
