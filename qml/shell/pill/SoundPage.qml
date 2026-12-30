// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

SubPage {
    id: page
    readonly property var audio: Services.audio
    title: qsTr("Sound")
    extra: Button { flat: true; icon: "configure"; tip: qsTr("Sound settings"); onClicked: { page.done(); Launcher.kdeSettings("kcm_pulseaudio"); } }
    Label { text: qsTr("Play through"); soft: true; height: 28 }
    Repeater {
        model: page.audio?.sinks ?? null
        Line {
            required property var model
            readonly property var device: model.PulseObject
            icon: /headphone|headset/i.test(device.description) ? "audio-headphones" : "audio-speakers"
            text: device.description
            on: device.default
            onClicked: device.default = true
        }
    }
    Label { visible: apps.count > 0; text: qsTr("Apps"); soft: true; height: 28 }
    Repeater {
        id: apps
        model: page.audio?.streams ?? null
        Item {
            id: app
            required property var model
            readonly property var stream: model.PulseObject
            visible: !stream.virtualStream
            width: parent.width; height: visible ? 48 : 0
            Icon { id: pic; x: 12; anchors.verticalCenter: parent.verticalCenter; source: app.stream.iconName || "audio-volume-high"; size: 22 }
            Label { id: label; anchors { left: pic.right; leftMargin: 12; verticalCenter: parent.verticalCenter } width: 110; text: app.stream.client?.name ?? app.stream.name }
            Slider { anchors { left: label.right; leftMargin: 8; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } name: label.text; value: page.audio.volumeOf(app.stream); onMoved: v => page.audio.setVolumeOf(app.stream, v) }
        }
    }
}
