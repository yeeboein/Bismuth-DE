// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"
import "../desktop"

// The control centre's window: next to the dock, by the clock that opened it. A click anywhere else closes it.
Window {
    id: win
    property Menu menu
    property var dock: null          // the one it belongs to, if there is any
    property bool open: false
    color: "transparent"
    visible: false
    width: screen.width
    height: screen.height
    LayerShell.Window.scope: "bismuth-centre"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityExclusive

    function toggle(from, page) {
        if (open && page && inside.item?.page !== page) inside.item.page = page;
        else open ? close() : show(from, page);
    }
    function show(from, page) {
        shut.stop();
        dock = from ?? null;
        if (dock) screen = dock.screen;
        visible = true; open = true;
        if (page) Qt.callLater(() => { if (inside.item) inside.item.page = page; });
        requestActivate();
        Services.notifications?.seen();
    }
    function close() { open = false; shut.restart(); }
    Timer { id: shut; interval: Theme.duration + 20; onTriggered: win.visible = false }

    // Another window came to the front
    Connections {
        target: win.open ? win.dock?.tasks ?? null : null
        function onActiveTaskChanged() { if (win.dock.tasks.activeTask.valid) win.close(); }
    }

    readonly property real away: dock ? dock.thick + Config.dockGap + 10 : 12
    readonly property real farEnd: dock ? dock.end : 0
    readonly property rect place: {
        const w = panel.width, h = panel.height, clamp = (v, most) => Math.round(Math.max(12, Math.min(v, most - 12)));
        if (!dock) return Qt.rect(width - w - 12, height - h - 12, w, h);
        if (dock.upright) return Qt.rect(dock.atLeft ? away : width - away - w, clamp(farEnd - h, height - h), w, h);
        return Qt.rect(clamp(farEnd - w, width - w), dock.atTop ? away : height - away - h, w, h);
    }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: win.close() }
    Panel {
        id: panel
        property real shift: win.open ? 0 : 14
        Behavior on shift { NumberAnimation { duration: Theme.duration; easing.type: Theme.easing; onRunningChanged: Services.moving += running ? 1 : -1 } }
        x: win.place.x + (win.dock?.upright ? (win.dock.atLeft ? -shift : shift) : 0)
        y: win.place.y + (win.dock?.upright ? 0 : win.dock?.atTop ? -shift : shift)
        opacity: win.open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.duration } }
        width: Config.ccWidth
        height: Math.round(inside.item?.implicitHeight ?? 200)
        Behavior on height { enabled: win.open; NumberAnimation { duration: Theme.duration; easing.type: Theme.easing } }
        clip: true
        readonly property rect box: Qt.rect(x, y, width, height)
        onBoxChanged: blur()
        onVisibleChanged: Qt.callLater(blur)
        function blur() { Shell.setBlur(win, box, radius, Config.blur && win.open && Config.panelOpacity < 100); }
        MouseArea { anchors.fill: parent }
        Loader {
            id: inside
            anchors.fill: parent
            active: win.visible
            focus: true
            sourceComponent: ControlCentre { limit: win.height - win.away - 24; menu: win.menu; host: win; onDone: win.close() }
        }
    }
}
