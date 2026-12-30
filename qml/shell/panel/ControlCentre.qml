// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"
import "../desktop"

// Wi-Fi, Bluetooth, sound, brightness, Focus mode and notifications in one panel.
// Tab and the arrow keys reach everything; Escape goes back a page, then closes.
FocusScope {
    id: root
    property real limit: 800
    property Menu menu
    property Window host
    property string page: ""       // "", wifi, bluetooth, sound, calendar
    property point trayAt
    signal done

    implicitWidth: Config.ccWidth
    implicitHeight: Math.min(limit, (page ? sub.implicitHeight : body.implicitHeight) + 28)
    focus: true
    Keys.onEscapePressed: page ? page = "" : done()
    Keys.onDownPressed: nextItemInFocusChain(true)?.forceActiveFocus()
    Keys.onUpPressed: nextItemInFocusChain(false)?.forceActiveFocus()
    Component.onCompleted: { tiles.forceActiveFocus(); Services.media?.refresh(); }

    readonly property var audio: Services.audio
    readonly property var net: Services.network
    readonly property var blue: Services.bluetooth
    readonly property var notes: Services.notifications
    readonly property var power: Services.power

    // Every button there is. The ones in Config.ccTiles are shown, in that order.
    readonly property var allTiles: ({
        wifi: { name: qsTr("Wi-Fi"), icon: net?.icon ?? "network-offline", on: net?.enabled ?? false, detail: net ? (net.enabled || !net.hasWifi ? net.name : qsTr("Off")) : qsTr("Not available"), toggle: () => net?.setEnabled(!net.enabled), more: "wifi" },
        bluetooth: { name: qsTr("Bluetooth"), icon: "network-bluetooth", on: blue?.enabled ?? false, detail: blue?.available ? blue.name : qsTr("Not available"), toggle: () => blue?.setEnabled(!blue.enabled), more: "bluetooth" },
        focus: { name: qsTr("Focus mode"), icon: "notifications-disabled", on: notes?.focus ?? false, detail: notes?.focus ? qsTr("Quiet") : qsTr("Off"), toggle: () => notes?.setFocus(!notes.focus) },
        dark: { name: qsTr("Dark"), icon: "contrast", on: Look.dark, detail: Look.dark ? qsTr("On") : qsTr("Off"), toggle: () => Config.set("scheme", Look.dark ? "light" : "dark") },
        night: { name: qsTr("Night light"), icon: "redshift-status-on", on: !(Services.brightness?.nightInhibitor.inhibited ?? true), detail: qsTr("Warmer at night"), toggle: () => Services.brightness?.nightInhibitor.toggleInhibition(), kcm: "kcm_nightlight" },
        awake: { name: qsTr("Stay awake"), icon: "system-suspend-inhibited", on: power?.awake ?? false, detail: power?.awake ? qsTr("Won't sleep") : qsTr("Off"), toggle: () => power?.setAwake(!power.awake) },
        mic: { name: qsTr("Microphone"), icon: audio?.micMuted ? "microphone-sensitivity-muted" : "microphone-sensitivity-high", on: !(audio?.micMuted ?? true), detail: audio?.micMuted ? qsTr("Muted") : qsTr("On"), toggle: () => audio?.setMicMuted(!audio.micMuted) },
        tiling: { name: qsTr("Tiling"), icon: "view-split-left-right", on: System.tiledDesktops.includes(String(Services.desktops?.current ?? "")), detail: qsTr("This workspace"), toggle: () => System.toggleTiling() },
        layout: { name: qsTr("KDE layout"), icon: "plasma-symbolic", on: false, detail: qsTr("Panel and start menu"), toggle: () => { root.done(); Shell.action("layout"); } },
        shot: { name: qsTr("Screenshot"), icon: "camera-photo", on: false, detail: qsTr("Pick an area"), toggle: () => { root.done(); Launcher.run(["spectacle", "-r"]); } },
        phone: { name: qsTr("Phone"), icon: "smartphone", on: false, detail: "KDE Connect", toggle: () => { root.done(); Launcher.kdeSettings("kcm_kdeconnect"); } },
        display: { name: qsTr("Displays"), icon: "video-display", on: false, detail: qsTr("Arrange screens"), toggle: () => { root.done(); Launcher.kdeSettings("kcm_kscreen"); } }
    })

    component Tile: Rectangle {
        id: tile
        required property string modelData
        readonly property var t: root.allTiles[modelData]
        visible: !!t
        width: Math.floor((tiles.width - 8 * (Config.ccColumns - 1)) / Config.ccColumns)
        height: Config.ccButtonHeight
        radius: Theme.inner(14)
        color: t?.on ? Theme.accent : area.containsMouse ? Theme.hover : Theme.raised
        readonly property color ink: t?.on ? Theme.onAccent : Theme.text
        Behavior on color { ColorAnimation { duration: Theme.duration } }
        activeFocusOnTab: true
        Accessible.role: Accessible.CheckBox
        Accessible.name: t?.name ?? ""
        Accessible.checked: t?.on ?? false
        Keys.onSpacePressed: t.toggle()
        Keys.onReturnPressed: t.more ? root.page = t.more : t.toggle()
        Keys.onRightPressed: t.more ? root.page = t.more : nextItemInFocusChain(true).forceActiveFocus()
        Icon { id: tic; x: 14; anchors.verticalCenter: parent.verticalCenter; source: tile.t?.icon ?? ""; mono: true; color: tile.ink; size: 22 }
        Column {
            anchors { left: tic.right; leftMargin: 12; right: chevron.visible ? chevron.left : parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            Label { width: parent.width; text: tile.t?.name ?? ""; color: tile.ink; font.weight: Font.DemiBold }
            Label { visible: tile.height >= 50 && tile.width > 130; width: parent.width; text: tile.t?.detail ?? ""; color: tile.ink; opacity: 0.75; scaleBy: 0.88 }
        }
        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: e => e.button === Qt.RightButton && tile.t.kcm ? (root.done(), Launcher.kdeSettings(tile.t.kcm)) : e.button === Qt.RightButton && tile.t.more ? root.page = tile.t.more : tile.t.toggle()
        }
        Item {
            id: chevron
            visible: !!tile.t?.more
            anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
            width: 34
            Icon { anchors.centerIn: parent; source: "go-next"; mono: true; color: tile.ink; size: 16 }
            TapHandler { onTapped: root.page = tile.t.more }
        }
        FocusRing { }
    }

    Flickable {
        anchors { fill: parent; margins: 14 }
        visible: root.page === ""
        contentHeight: body.implicitHeight
        clip: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            width: parent.width
            spacing: 12

            Item {
                width: parent.width; height: 40
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    Label {
                        id: today
                        text: Qt.locale().toString(new Date(), "dddd d MMMM"); font.weight: Font.DemiBold; scaleBy: 1.15
                        activeFocusOnTab: true
                        font.underline: overDate.hovered
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Open the calendar")
                        Keys.onReturnPressed: root.page = "calendar"
                        HoverHandler { id: overDate; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: root.page = "calendar" }
                        FocusRing { }
                    }
                    Label {
                        visible: root.power?.hasBattery ?? false
                        text: qsTr("Battery %1%").arg(root.power?.percent ?? 0) + (root.power?.left ? ", " + root.power.left : "")
                        soft: true; scaleBy: 0.9
                    }
                }
                Row {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    spacing: 6
                    Button { icon: "configure"; tip: qsTr("Settings"); onClicked: { root.done(); Launcher.settings(); } }
                    Button { icon: "system-lock-screen"; tip: qsTr("Lock"); onClicked: { root.done(); System.lock(); } }
                    Button {
                        id: off
                        icon: "system-shutdown"; tip: qsTr("Power")
                        onClicked: {
                            const p = off.mapToItem(null, off.width / 2, 0);
                            root.done();
                            root.menu.show(root.host.screen, Qt.point(p.x, p.y), [
                                { text: qsTr("Sleep"), icon: "system-suspend", run: () => System.leave("suspend") },
                                { text: qsTr("Log out"), icon: "system-log-out", run: () => System.leave("logout") },
                                { text: qsTr("Restart"), icon: "system-reboot", run: () => System.leave("reboot") },
                                { text: qsTr("Shut down"), icon: "system-shutdown", danger: true, run: () => System.leave("shutdown") }]);
                        }
                    }
                }
            }
            Flow {
                id: tiles
                width: parent.width
                spacing: 8
                onActiveFocusChanged: if (activeFocus && children.length) children[0].forceActiveFocus()
                Repeater { model: Config.ccTiles; delegate: Tile { } }
            }
            Row {
                width: parent.width
                spacing: 8
                Slider {
                    width: parent.width - more.width - 8
                    thick: true
                    name: qsTr("Volume")
                    icon: root.audio?.icon ?? "audio-volume-muted"
                    enabled: !!root.audio?.sink
                    value: root.audio?.muted ? 0 : root.audio?.volume ?? 0
                    onMoved: v => root.audio.setVolume(v)
                    onIconClicked: root.audio.setMuted(!root.audio.muted)
                }
                Button { id: more; height: Theme.row; width: height; icon: "go-next"; iconSize: 16; tip: qsTr("Sound devices and apps"); onClicked: root.page = "sound" }
            }
            Slider {
                visible: Services.brightness?.available ?? false
                width: parent.width
                thick: true
                name: qsTr("Brightness")
                icon: "video-display-brightness"
                value: Services.brightness?.value ?? 0
                onMoved: v => Services.brightness.set(v)
            }

            Rectangle {   // music
                visible: Config.ccMedia && (Services.media?.active ?? false)
                width: parent.width
                height: 108
                radius: Theme.inner(14)
                color: Theme.raised
                clip: true
                Rectangle {
                    id: cover
                    x: 12; y: 12; width: 56; height: 56; radius: Theme.inner(20); color: Theme.hover; clip: true
                    Icon { anchors.centerIn: parent; source: "media-album-cover"; mono: true; color: Theme.soft; size: 30 }
                    Image { anchors.fill: parent; source: Services.media?.art ?? ""; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(112, 112); asynchronous: true }
                }
                Column {
                    anchors { left: cover.right; leftMargin: 12; right: buttons.left; rightMargin: 8; verticalCenter: cover.verticalCenter }
                    Label { width: parent.width; text: Services.media?.title ?? ""; font.weight: Font.DemiBold }
                    Label { width: parent.width; text: Services.media?.artist || Services.media?.app || ""; soft: true; scaleBy: 0.9 }
                }
                Row {
                    id: buttons
                    anchors { right: parent.right; rightMargin: 8; verticalCenter: cover.verticalCenter }
                    Button { flat: true; icon: "media-skip-backward"; tip: qsTr("Previous"); onClicked: Services.media.previous() }
                    Button { flat: true; icon: Services.media?.playing ? "media-playback-pause" : "media-playback-start"; tip: qsTr("Play or pause"); onClicked: Services.media.toggle() }
                    Button { flat: true; icon: "media-skip-forward"; tip: qsTr("Next"); onClicked: Services.media.next() }
                }
                Slider {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12; bottomMargin: 8 }
                    name: qsTr("Position in the song")
                    value: Services.media?.length ? Services.media.position / Services.media.length : 0
                    onMoved: v => Services.media.seek(v)
                    Timer { interval: 1000; repeat: true; running: root.visible && (Services.media?.playing ?? false); onTriggered: Services.media.refresh() }
                }
            }
            Repeater {   // timers
                model: Services.timers
                Rectangle {
                    required property var modelData
                    width: body.width; height: 44; radius: Theme.inner(14); color: Theme.raised
                    Icon { x: 14; anchors.verticalCenter: parent.verticalCenter; source: "chronometer"; mono: true; color: Theme.accentText; size: 20 }
                    Label { x: 46; anchors.verticalCenter: parent.verticalCenter; text: parent.modelData.name + "   " + Services.clock(Math.max(0, parent.modelData.ends - Services.now)) }
                    Button { anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } flat: true; height: 32; text: qsTr("Stop"); onClicked: Services.removeTimer(parent.modelData.id) }
                }
            }
            Loader {
                active: Config.ccStats
                visible: active
                width: parent.width
                sourceComponent: Row {
                    spacing: 8
                    Component.onCompleted: System.watchStats = true
                    Component.onDestruction: System.watchStats = false
                    component Stat: Rectangle {
                        property string name
                        property real value
                        property string detail
                        width: (body.width - 8) / 2; height: 60; radius: Theme.inner(14); color: Theme.raised
                        Label { x: 14; y: 10; text: parent.name; soft: true; scaleBy: 0.9 }
                        Label { anchors { right: parent.right; rightMargin: 14 } y: 10; text: parent.detail; scaleBy: 0.9 }
                        Rectangle { x: 14; y: 38; width: parent.width - 28; height: 6; radius: 3; color: Theme.hover; Rectangle { height: 6; radius: 3; color: Theme.accent; width: parent.width * parent.parent.value } }
                    }
                    Stat { name: qsTr("Processor"); value: System.cpu; detail: Math.round(System.cpu * 100) + "%" }
                    Stat { name: qsTr("Memory"); value: System.memory; detail: System.memoryText }
                }
            }
            Flow {   // apps in the background
                visible: Config.ccTray && Tray.items.length > 0
                width: parent.width
                spacing: 6
                Repeater {
                    model: Tray.items
                    Button {
                        id: tray
                        required property var modelData
                        width: 38; height: 38
                        tip: modelData.title
                        Icon { anchors.centerIn: parent; source: tray.modelData.icon; size: 22 }
                        onClicked: Tray.activate(modelData.id)
                        onRightClicked: { root.trayAt = tray.mapToItem(null, tray.width / 2, 0); Tray.openMenu(modelData.id); }
                    }
                }
                Connections {
                    target: Tray
                    function onMenuReady(id, entries) {
                        const item = Tray.items.find(i => i.id === id);
                        root.done();
                        root.menu.show(root.host.screen, root.trayAt, entries.map(e => ({ text: e.label, icon: e.icon, separator: e.separator, enabled: e.enabled, checked: e.checked, depth: e.depth, run: e.parent ? null : () => Tray.clickMenu(id, e.id) })), item?.title);
                    }
                }
            }
            Item {
                width: parent.width; height: 32
                Label { anchors.verticalCenter: parent.verticalCenter; text: (listed.count) ? qsTr("Notifications") : qsTr("No notifications"); font.weight: Font.DemiBold; soft: !(listed.count) }
                Button { visible: (listed.count) > 0; anchors { right: parent.right; verticalCenter: parent.verticalCenter } flat: true; height: 30; text: qsTr("Clear"); onClicked: root.notes.clear() }
            }
            Column {
                width: parent.width
                spacing: 8
                Repeater {
                    id: listed
                    model: root.notes?.history ?? null
                    delegate: NotificationCard { width: body.width; source: root.notes.history; radius: Theme.inner(14) }
                }
            }
        }
    }

    // ---- the pages behind the arrows ----------------------------------------------------------------------------------
    Loader {
        id: sub
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        active: root.page !== ""
        source: root.page === "wifi" ? "WifiPage.qml" : root.page === "bluetooth" ? "BluetoothPage.qml" : root.page === "sound" ? "SoundPage.qml" : root.page === "calendar" ? "CalendarPage.qml" : ""
        onLoaded: { item.maximum = Qt.binding(() => root.limit - 40); item.forceActiveFocus(); }
        Connections { target: sub.item; function onBack() { root.page = ""; tiles.forceActiveFocus(); } function onDone() { root.done(); } }
    }
}
