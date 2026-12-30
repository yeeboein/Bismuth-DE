// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"
import "../desktop"

// One small pill with the time. It grows for music, calls, timers, volume and notifications, and all the way into the
// control centre when you click it.
Window {
    id: win
    property bool main: true
    property Menu menu
    property bool open: false          // the control centre
    property bool roomy: false         // the window is big while it is open or still closing

    color: "transparent"
    visible: true
    width: roomy ? screen.width : Math.min(screen.width, 760)
    height: roomy ? screen.height : 260
    LayerShell.Window.scope: "dock"   // so KWin keeps it out of window lists and Overview
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | (Config.pillAlign === "left" ? LayerShell.Window.AnchorLeft : Config.pillAlign === "right" ? LayerShell.Window.AnchorRight : 0)
    LayerShell.Window.exclusionZone: Config.pillReserve && !Config.pillHide ? Config.pillGap + Config.pillHeight : 0
    LayerShell.Window.keyboardInteractivity: open ? LayerShell.Window.KeyboardInteractivityExclusive : LayerShell.Window.KeyboardInteractivityNone

    function toggle() { open ? close() : show(); }
    function show() { shut.stop(); roomy = true; open = true; requestActivate(); }
    function close() { open = false; shut.restart(); }
    Timer { id: shut; interval: Theme.duration + 40; onTriggered: win.roomy = false }

    // ---- what it says right now ------------------------------------------------------------------------------------
    property var osd: null             // { kind, icon, percent, text }
    property bool ready: false         // the services announce their state when they start; that isn't news
    Timer { interval: 2500; running: true; onTriggered: win.ready = true }
    function flash(o, ms) { if (ready) { osd = o; osdTimer.interval = ms; osdTimer.restart(); } }
    Timer { id: osdTimer; onTriggered: win.osd = null }
    Connections {
        target: System
        function onOsd(kind, icon, percent, text) {
            const level = kind === "volume" || kind === "brightness" || kind === "mic" || kind === "keyboard";
            if (level && !Config.pillVolume) return;
            win.flash({ kind: kind, icon: icon, percent: percent, text: text }, 1600);
        }
    }
    Connections {
        target: Services.desktops
        function onCurrentChanged() {
            if (Config.pillWorkspace) win.flash({ kind: "workspace", icon: "", percent: -1, text: Services.desktops.name }, 1300);
        }
    }
    readonly property var notices: Services.notifications?.popups ?? null
    readonly property bool notice: main && Config.notifPopups && Config.notifPosition === "pill" && (Services.notifications?.waiting ?? 0) > 0
    readonly property var call: Config.pillCalls ? (Services.audio?.micUsers ?? []).find(u => u.call) ?? null : null
    readonly property bool music: Config.pillMusic && (Services.media?.active ?? false) && (Services.media.playing || Config.pillMusicStopped)
    property int callStarted: 0
    onCallChanged: callStarted = call ? Services.seconds() : 0

    readonly property string mode: open ? "open" : notice ? "notice" : osd ? "osd" : "line"

    // ---- hiding ----------------------------------------------------------------------------------------------------
    readonly property bool hidden: Config.pillHide && mode === "line" && !hover.hovered && !linger.running && !call
    Timer { id: linger; interval: 700 }
    property real away: hidden ? 1 : 0
    Behavior on away { NumberAnimation { duration: Theme.duration; easing.type: Theme.easing } }

    readonly property rect box: Qt.rect(pill.x, pill.y, pill.width, pill.height)
    readonly property rect strip: Qt.rect(pill.x, 0, pill.width, hidden ? 3 : pill.y + 1)
    function reshape() {
        Shell.setInput(win, win.open ? null : win.hidden ? [strip] : [box, strip]);
        Shell.setBlur(win, box, pill.radius, Config.blur && !hidden && Config.panelOpacity < 100);
    }
    onBoxChanged: reshape()
    onOpenChanged: reshape()
    onHiddenChanged: reshape()
    onRoomyChanged: Qt.callLater(reshape)
    onVisibleChanged: Qt.callLater(reshape)

    MouseArea { anchors.fill: parent; enabled: win.open; onPressed: win.close() }

    Panel {
        id: pill
        readonly property Item view: win.mode === "open" ? centre.item : win.mode === "notice" ? noticeView.item : win.mode === "osd" ? osdView : line
        width: Math.round(view?.implicitWidth ?? 100)
        height: Math.round(view?.implicitHeight ?? Config.pillHeight)
        radius: win.mode === "open" || win.mode === "notice" ? Theme.radius : Math.min(Theme.radius, height / 2)
        x: Config.pillAlign === "left" ? 12 : Config.pillAlign === "right" ? win.width - width - 12 : Math.round((win.width - width) / 2)
        y: Math.round(Config.pillGap - (Config.pillGap + height + 4) * win.away)
        clip: true
        Behavior on width { enabled: win.visible; NumberAnimation { duration: Theme.duration; easing.type: Theme.easing; onRunningChanged: Services.moving += running ? 1 : -1 } }
        Behavior on height { NumberAnimation { duration: Theme.duration; easing.type: Theme.easing } }
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("%1. Open the control centre").arg(line.time)

        HoverHandler { id: hover; onHoveredChanged: if (!hovered) linger.restart() }
        MouseArea {
            anchors.fill: parent
            enabled: !win.open
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: e => {
                if (e.button === Qt.LeftButton) win.show();
                else win.menu.show(win.screen, Qt.point(win.screen.width / 2, Config.pillGap + pill.height + 8), [
                    { text: qsTr("Pill settings"), icon: "configure", run: () => Launcher.settings("Pill") },
                    { text: qsTr("Start a 5 minute timer"), icon: "chronometer", run: () => Services.addTimer(5) },
                    { text: qsTr("Date and time"), icon: "clock", run: () => Launcher.kdeSettings("kcm_clock") }]);
            }
            onWheel: w => {
                const a = Services.audio;
                if (!a) return;
                a.setVolume(Math.max(0, Math.min(1, a.volume + (w.angleDelta.y > 0 ? 0.04 : -0.04))));
                System.osd("volume", a.icon, Math.round(a.volume * 100), "");
            }
        }

        PillLine { id: line; pill: win; opacity: win.mode === "line" ? 1 : 0; visible: opacity > 0; Behavior on opacity { NumberAnimation { duration: Theme.duration / 2 } } }
        PillOsd { id: osdView; osd: win.osd; opacity: win.mode === "osd" ? 1 : 0; visible: opacity > 0; Behavior on opacity { NumberAnimation { duration: Theme.duration / 2 } } }
        Loader {
            id: noticeView
            active: win.notice
            visible: win.mode === "notice"
            sourceComponent: Column {
                width: 400
                padding: 6
                Repeater {
                    model: win.notices
                    delegate: NotificationCard { width: 388; source: win.notices; popup: true }
                }
            }
        }
        Loader {
            id: centre
            active: win.roomy
            opacity: win.open ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.duration } }
            focus: win.open
            sourceComponent: ControlCentre { limit: win.screen.height - Config.pillGap - 24; menu: win.menu; host: win; onDone: win.close() }
        }
    }
}
