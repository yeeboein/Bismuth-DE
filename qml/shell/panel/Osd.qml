// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"

// Volume, brightness and short messages, for a moment.
Window {
    id: win
    property var osd: null                                    // { icon, percent, text }
    property var shown: ({ icon: "", percent: -1, text: "" })   // keeps its words while it fades
    readonly property bool level: shown.percent >= 0
    readonly property bool top: Config.osdPosition === "top"
    readonly property bool middle: Config.osdPosition === "middle"
    readonly property real dockRoom: Config.dockEnabled && Config.dockPosition === Config.osdPosition ? Config.dockSize + 2 * Config.dockPadding + Config.dockGap + 4 : 0

    color: "transparent"
    visible: false
    width: 480
    height: 100 + dockRoom
    LayerShell.Window.scope: "bismuth-osd"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: middle ? 0 : top ? LayerShell.Window.AnchorTop : LayerShell.Window.AnchorBottom
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    property bool ready: false         // the services announce their state when they start; that isn't news
    Timer { interval: 2500; running: true; onTriggered: win.ready = true }
    function flash(o, ms) {
        if (!ready || !Config.osd) return;
        shown = o; osd = o;
        gone.stop();
        visible = true;
        wait.interval = ms; wait.restart();
    }
    Timer { id: wait; onTriggered: { win.osd = null; gone.restart(); } }
    Timer { id: gone; interval: Theme.duration + 20; onTriggered: win.visible = false }
    onVisibleChanged: Qt.callLater(() => { Shell.setInput(win, []); panel.blur(); })
    Connections { target: System; function onOsd(kind, icon, percent, text) { win.flash({ icon: icon, percent: percent, text: text }, 1600); } }
    Connections {
        target: Services.desktops
        function onCurrentChanged() { if (Config.osdWorkspace) win.flash({ icon: "", percent: -1, text: Services.desktops.name }, 1300); }
    }

    Panel {
        id: panel
        width: win.level ? 300 : words.implicitWidth + 44
        height: 50
        radius: Math.min(Theme.radius, height / 2)
        x: Math.round((win.width - width) / 2)
        y: win.middle ? 25 : win.top ? win.dockRoom + 18 : win.height - win.dockRoom - 18 - height
        opacity: win.osd ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.duration } }
        onWidthChanged: blur()
        function blur() { Shell.setBlur(win, Qt.rect(x, y, width, height), radius, Config.blur && Config.panelOpacity < 100); }
        Accessible.role: Accessible.StatusBar
        Accessible.name: win.shown.text || win.shown.percent + "%"
        Row {
            id: words
            visible: !win.level
            anchors.centerIn: parent
            spacing: 10
            Icon { visible: !!win.shown.icon; source: win.shown.icon; mono: true; size: 20; anchors.verticalCenter: parent.verticalCenter }
            Label { text: win.shown.text; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, 400) }
        }
        Icon { id: pic; visible: win.level; x: 18; anchors.verticalCenter: parent.verticalCenter; source: win.shown.icon; mono: true; size: 20 }
        Rectangle {
            visible: win.level
            anchors { left: pic.right; leftMargin: 14; right: number.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            height: 6; radius: 3; color: Theme.hover
            Rectangle {
                width: parent.width * Math.min(1, win.shown.percent / 100); height: 6; radius: 3; color: Theme.accent
                Behavior on width { NumberAnimation { duration: Theme.duration / 2 } }
            }
        }
        Label { id: number; visible: win.level; anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter } width: 30; horizontalAlignment: Text.AlignRight; text: win.shown.percent; font.features: ({ "tnum": 1 }) }
    }
}
