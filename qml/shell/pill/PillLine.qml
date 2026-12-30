// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

// The pill at rest: the time, and whatever is going on.
Item {
    id: root
    required property var pill
    property date now: new Date()
    readonly property string time: Qt.formatTime(now, (Config.clock24 ? "HH:mm" : "h:mm") + (Config.clockSeconds ? ":ss" : "") + (Config.clock24 ? "" : " ap"))
    readonly property string day: Config.clockDate === "none" ? "" : Qt.locale().toString(now, Config.clockDate === "long" ? "dddd d MMMM" : "ddd d")
    implicitHeight: Config.pillHeight
    implicitWidth: row.implicitWidth + Config.pillHeight * 0.9
    readonly property int art: Config.pillHeight - 10

    Timer {
        // Wakes up once a minute, on the minute, unless seconds are shown.
        interval: Config.clockSeconds ? 1000 - root.now.getMilliseconds() : 60000 - root.now.getSeconds() * 1000 - root.now.getMilliseconds() + 20
        running: true
        repeat: true
        onTriggered: root.now = new Date()
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 12
        height: parent.height

        Row {   // a call
            visible: root.pill.call !== null
            height: parent.height
            spacing: 8
            Icon { anchors.verticalCenter: parent.verticalCenter; source: "call-start"; mono: true; color: Theme.good; size: 16 }
            Label { height: parent.height; text: root.pill.call?.name ?? ""; width: Math.min(140, implicitWidth); font.weight: Font.DemiBold }
            Label { height: parent.height; text: Services.clock(Math.max(0, tick.now - root.pill.callStarted)); color: Theme.good; font.features: ({ "tnum": 1 }) }
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                source: Services.audio?.micMuted ? "microphone-sensitivity-muted" : "microphone-sensitivity-high"
                mono: true; size: 18
                color: Services.audio?.micMuted ? Theme.bad : Theme.text
                TapHandler { onTapped: Services.audio.setMicMuted(!Services.audio.micMuted) }
            }
            Timer { id: tick; property int now: 0; interval: 1000; repeat: true; triggeredOnStart: true; running: root.pill.call !== null; onTriggered: now = Services.seconds() }
        }
        Row {   // music
            visible: root.pill.music
            height: parent.height
            spacing: 8
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: root.art; height: root.art
                radius: Theme.inner(5)
                color: Theme.raised
                clip: true
                Icon { anchors.centerIn: parent; size: parent.width * 0.7; source: "media-album-cover"; mono: true; color: Theme.soft }
                Image { anchors.fill: parent; source: Services.media?.art ?? ""; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(64, 64); asynchronous: true }
            }
            Label { height: parent.height; text: Services.media?.title ?? ""; width: Math.min(150, implicitWidth) }
        }
        Row {   // timer
            visible: Config.pillTimers && Services.nextTimer !== null
            height: parent.height
            spacing: 6
            Icon { anchors.verticalCenter: parent.verticalCenter; source: "chronometer"; mono: true; color: Theme.accentText; size: 16 }
            Label { height: parent.height; text: Services.clock(Services.timeLeft); color: Theme.accentText; font.features: ({ "tnum": 1 }) }
        }
        Label { height: parent.height; visible: root.day !== ""; text: root.day; soft: true }
        Label { height: parent.height; text: root.time; font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
        Icon {
            visible: Services.notifications?.focus ?? false
            anchors.verticalCenter: parent.verticalCenter
            source: "notifications-disabled"; mono: true; color: Theme.soft; size: 16
        }
        Row {
            readonly property var p: Services.power
            visible: (p?.hasBattery ?? false) && (Config.pillBattery === "always" || Config.pillBattery === "low" && p.percent <= 20 && !p.charging)
            height: parent.height
            spacing: 4
            Icon { anchors.verticalCenter: parent.verticalCenter; source: parent.p?.icon ?? ""; mono: true; size: 18; color: (parent.p?.percent ?? 100) <= 20 && !parent.p.charging ? Theme.bad : Theme.text }
            Label { height: parent.height; text: (parent.p?.percent ?? 0) + "%" }
        }
        Row {   // somebody is listening or watching
            visible: Config.pillPrivacy && (camera.visible || mic.visible)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 5
            Rectangle { id: camera; visible: System.cameraUsers.length > 0; width: 8; height: 8; radius: 4; color: Theme.good; Accessible.name: qsTr("The camera is on") }
            Rectangle { id: mic; visible: (Services.audio?.micUsers.length ?? 0) > 0; width: 8; height: 8; radius: 4; color: Theme.warn; Accessible.name: qsTr("The microphone is on") }
        }
    }
}
