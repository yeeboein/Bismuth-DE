// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

// The end of the dock: the time, and whatever is going on. A click opens the control centre.
Item {
    id: root
    required property var dock
    readonly property bool upright: dock.upright
    readonly property real length: visible ? (upright ? parts.implicitHeight : parts.implicitWidth) + 16 : 0
    readonly property real icon: Config.statusIconSize
    readonly property int most: 150       // the longest name shown

    // ---- the time ------------------------------------------------------------------------------------------------------
    property date now: new Date()
    readonly property string time: Config.clockFormat !== "" ? Qt.locale().toString(now, Config.clockFormat)
        : Qt.formatTime(now, (Config.clock24 ? "HH:mm" : "h:mm") + (Config.clockSeconds ? ":ss" : "") + (Config.clock24 || upright ? "" : " ap"))
    readonly property string day: Config.clockFormat !== "" || Config.clockDate === "none" ? "" : Qt.locale().toString(now, Config.clockDate === "long" && !upright ? "dddd d MMMM" : "ddd d")
    readonly property bool ticking: Config.clockSeconds || /s/.test(Config.clockFormat)
    Timer {
        // Wakes up once a minute, on the minute, unless seconds are shown.
        interval: root.ticking ? 1000 - root.now.getMilliseconds() : 60000 - root.now.getSeconds() * 1000 - root.now.getMilliseconds() + 20
        running: true; repeat: true
        onTriggered: root.now = new Date()
    }

    // ---- a call ----------------------------------------------------------------------------------------------------------
    readonly property var call: (Services.audio?.micUsers ?? []).find(u => u.call) ?? null
    property int callStarted: 0
    onCallChanged: callStarted = call ? Services.seconds() : 0

    Rectangle {
        anchors { fill: parent; margins: 5 }
        radius: Theme.radiusInner
        color: hover.hovered ? Qt.alpha(Theme.hover, 0.6) : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.duration / 2 } }
    }
    HoverHandler { id: hover }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("%1. Open the control centre").arg(time + " " + day)
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: e => e.button === Qt.RightButton ? root.openMenu() : root.dock.centre("")
        onWheel: w => {
            const a = Services.audio;
            if (!a) return;
            a.setVolume(Math.max(0, Math.min(1, a.volume + (w.angleDelta.y > 0 ? 0.04 : -0.04))));
            System.osd("volume", a.icon, Math.round(a.volume * 100), "");
        }
    }
    function openMenu() {
        const at = mapToItem(null, width / 2, height / 2), d = dock, s = d.screen, away = d.thick + Config.dockGap + 12;
        d.menu.show(s, d.upright ? Qt.point(d.atLeft ? away + 130 : s.width - away - 130, at.y) : Qt.point(at.x, d.atTop ? away : s.height - away), [
            { text: qsTr("Status and clock settings"), icon: "configure", run: () => Launcher.settings("Status and clock") },
            { text: qsTr("Start a 5 minute timer"), icon: "chronometer", run: () => Services.addTimer(5) },
            { text: qsTr("Date and time"), icon: "clock", run: () => Launcher.kdeSettings("kcm_clock") }]);
    }

    // ---- the parts, in the order you gave them -----------------------------------------------------------------------------
    component Sign: Icon { mono: true; size: root.icon }
    component Words: Label { visible: text !== ""; font.features: ({ "tnum": 1 }); scaleBy: root.upright ? 0.85 : 1 }
    // Side by side in a dock along the bottom, on top of each other in one at the side.
    component Pair: Grid {
        columns: root.upright ? 1 : 9
        horizontalItemAlignment: Grid.AlignHCenter
        verticalItemAlignment: Grid.AlignVCenter
        spacing: 6
    }
    readonly property var kinds: ({ music: music, timer: timer, call: calling, privacy: privacy, tray: tray, focus: focusSign, network: network, bluetooth: bluetooth, volume: volume, battery: battery, cpu: cpu, memory: memory, workspace: workspace, notifications: unread, clock: clock })

    Grid {
        id: parts
        anchors.centerIn: parent
        columns: root.upright ? 1 : 99
        spacing: 11
        horizontalItemAlignment: Grid.AlignHCenter
        verticalItemAlignment: Grid.AlignVCenter
        Repeater {
            model: Config.statusItems
            Loader { required property string modelData; sourceComponent: root.kinds[modelData] ?? null; visible: item?.shown ?? false }
        }
    }
    Component {
        id: clock
        Grid {
            readonly property bool shown: true
            columns: Config.clockStacked || root.upright ? 1 : 2
            horizontalItemAlignment: Config.clockStacked || root.upright ? Grid.AlignHCenter : Grid.AlignLeft
            columnSpacing: 8
            LayoutMirroring.enabled: !Config.clockStacked && !root.upright
            Words { text: root.time; font.weight: Font.DemiBold }
            Words { text: root.day; soft: true; scaleBy: Config.clockStacked || root.upright ? 0.8 : 1 }
        }
    }
    Component {
        id: calling
        Pair {
            readonly property bool shown: root.call !== null
            Sign { source: "call-start"; color: Theme.good }
            Words { visible: !root.upright; text: root.call?.name ?? ""; width: Math.min(root.most, implicitWidth); font.weight: Font.DemiBold }
            Words { text: Services.clock(Math.max(0, tick.now - root.callStarted)); color: Theme.good }
            Sign {
                source: Services.audio?.micMuted ? "microphone-sensitivity-muted" : "microphone-sensitivity-high"
                color: Services.audio?.micMuted ? Theme.bad : Theme.text
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: Services.audio.setMicMuted(!Services.audio.micMuted) }
            }
            Timer { id: tick; property int now: 0; interval: 1000; repeat: true; triggeredOnStart: true; running: root.call !== null; onTriggered: now = Services.seconds() }
        }
    }
    Component {
        id: music
        Pair {
            readonly property bool shown: (Services.media?.active ?? false) && Services.media.playing
            Rectangle {
                width: root.icon + 10; height: width
                radius: Math.min(Theme.radiusInner, width / 3)
                color: Theme.raised
                clip: true
                Icon { anchors.centerIn: parent; size: parent.width * 0.7; source: "media-album-cover"; mono: true; color: Theme.soft }
                Image { anchors.fill: parent; source: Services.media?.art ?? ""; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(64, 64); asynchronous: true }
            }
            Words { visible: !root.upright; text: Services.media?.title ?? ""; width: Math.min(root.most, implicitWidth) }
        }
    }
    Component {
        id: timer
        Pair {
            readonly property bool shown: Services.nextTimer !== null
            Sign { source: "chronometer"; color: Theme.accentText }
            Words { text: Services.clock(Services.timeLeft); color: Theme.accentText }
        }
    }
    Component {
        id: privacy   // somebody is listening or watching
        Pair {
            readonly property bool shown: camera.visible || mic.visible
            spacing: 4
            Rectangle { id: camera; visible: System.cameraUsers.length > 0; width: 8; height: 8; radius: 4; color: Theme.good; Accessible.name: qsTr("The camera is on") }
            Rectangle { id: mic; visible: (Services.audio?.micUsers.length ?? 0) > 0; width: 8; height: 8; radius: 4; color: Theme.warn; Accessible.name: qsTr("The microphone is on") }
        }
    }
    Component {
        id: tray
        Pair {
            readonly property bool shown: Tray.items.length > 0
            Repeater {
                model: Tray.items
                Icon {
                    id: one
                    required property var modelData
                    source: modelData.icon; size: root.icon
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.title
                    MouseArea {
                        anchors { fill: parent; margins: -4 }
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: e => e.button === Qt.RightButton ? Tray.openMenu(one.modelData.id) : Tray.activate(one.modelData.id)
                    }
                }
            }
        }
    }
    Component { id: focusSign; Sign { readonly property bool shown: Services.notifications?.focus ?? false; source: "notifications-disabled"; color: Theme.soft } }
    Component { id: network; Sign { readonly property bool shown: Services.network !== null; source: Services.network?.icon ?? ""; color: Theme.text } }
    Component { id: bluetooth; Sign { readonly property bool shown: Services.bluetooth?.enabled ?? false; source: "network-bluetooth" } }
    Component { id: volume; Sign { readonly property bool shown: !!Services.audio?.sink; source: Services.audio?.icon ?? "" } }
    Component {
        id: battery
        Pair {
            readonly property var p: Services.power
            readonly property bool shown: p?.hasBattery ?? false
            spacing: 3
            Sign { source: Services.power?.icon ?? ""; color: (Services.power?.percent ?? 100) <= 20 && !Services.power.charging ? Theme.bad : Theme.text }
            Words { visible: Config.batteryPercent; text: (Services.power?.percent ?? 0) + "%" }
        }
    }
    component Stat: Pair {
        property string name
        property real value
        readonly property bool shown: true
        Component.onCompleted: System.watchStats = true
        Words { text: name; soft: true; scaleBy: 0.85 }
        Words { text: Math.round(value * 100) + "%" }
    }
    Component { id: cpu; Stat { name: qsTr("CPU"); value: System.cpu } }
    Component { id: memory; Stat { name: qsTr("RAM"); value: System.memory } }
    Component { id: workspace; Words { readonly property bool shown: (Services.desktops?.ids.length ?? 0) > 1; text: Services.desktops?.name ?? ""; width: Math.min(root.most, implicitWidth) } }
    Component {
        id: unread
        Rectangle {
            readonly property int count: Services.notifications?.unread ?? 0
            readonly property bool shown: count > 0
            width: Math.max(height, number.implicitWidth + 10); height: root.icon + 2; radius: height / 2
            color: Theme.accent
            Words { id: number; anchors.centerIn: parent; text: parent.count > 99 ? "99+" : parent.count; color: Theme.onAccent; scaleBy: 0.8; font.weight: Font.Bold }
            Accessible.name: qsTr("%1 notifications").arg(count)
        }
    }
}
