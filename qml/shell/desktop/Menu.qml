// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell

// The one menu everything uses. entries: [{ text, icon, run, checked, enabled, danger, separator, depth }]
Window {
    id: win
    property var entries: []
    property point at
    property string title
    color: "transparent"
    visible: false
    width: screen.width
    height: screen.height
    LayerShell.Window.scope: "bismuth-menu"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityExclusive

    // at: where it should appear, in screen coordinates; it moves to stay on screen
    function show(screen, at, entries, title) {
        win.screen = screen;
        win.at = at;
        win.entries = entries.filter(e => e);
        win.title = title ?? "";
        win.visible = true;
        list.currentIndex = -1;
        list.forceActiveFocus();
    }
    function run(e) {
        if (!e || e.separator || e.enabled === false || !e.run) return;
        win.visible = false;
        e.run();
    }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: win.visible = false }
    Panel {
        id: panel
        width: 260
        height: list.height + 12 + (win.title ? 34 : 0)
        x: Math.max(8, Math.min(win.width - width - 8, win.at.x - width / 2))
        y: Math.max(8, Math.min(win.height - height - 8, win.at.y > win.height / 2 ? win.at.y - height : win.at.y))
        color: Theme.bg
        onVisibleChanged: if (visible) Shell.setBlur(win, Qt.rect(0, 0, 0, 0), 0, false)
        Label { visible: win.title !== ""; x: 18; y: 10; width: parent.width - 36; text: win.title; font.weight: Font.DemiBold }
        ListView {
            id: list
            x: 6; y: win.title ? 38 : 6
            width: parent.width - 12
            height: Math.min(contentHeight, win.height - 80)
            clip: true
            model: win.entries
            keyNavigationWraps: true
            Keys.onEscapePressed: win.visible = false
            Keys.onReturnPressed: win.run(win.entries[currentIndex])
            Keys.onSpacePressed: win.run(win.entries[currentIndex])
            Keys.onDownPressed: { do incrementCurrentIndex(); while (win.entries[currentIndex]?.separator) }
            Keys.onUpPressed: { do decrementCurrentIndex(); while (win.entries[currentIndex]?.separator) }
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool usable: !modelData.separator && modelData.enabled !== false && !!modelData.run
                width: list.width
                height: modelData.separator ? 9 : Theme.row - 6
                radius: Theme.inner(6)
                color: list.currentIndex === index && usable ? Theme.hover : "transparent"
                Accessible.role: Accessible.MenuItem
                Accessible.name: modelData.text ?? ""
                Rectangle { visible: !!row.modelData.separator; anchors.centerIn: parent; width: parent.width - 16; height: 1; color: Theme.line }
                Icon {
                    id: pic
                    visible: !row.modelData.separator && !!(row.modelData.icon || row.modelData.checked)
                    source: row.modelData.checked ? "checkmark" : row.modelData.icon ?? ""
                    mono: true; size: 18
                    color: row.modelData.danger ? Theme.bad : row.modelData.checked ? Theme.accentText : Theme.text
                    x: 12 + (row.modelData.depth ?? 0) * 14
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    visible: !row.modelData.separator
                    anchors { left: pic.right; leftMargin: 10; right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                    text: row.modelData.text ?? ""
                    color: row.modelData.danger ? Theme.bad : row.usable ? Theme.text : Theme.soft
                }
                HoverHandler { onHoveredChanged: if (hovered) list.currentIndex = row.index }
                TapHandler { onTapped: win.run(row.modelData) }
            }
        }
    }
}
