// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

Row {
    readonly property var m: Services.media
    padding: 16
    spacing: 14
    Rectangle {
        width: 84; height: 84; radius: Theme.inner(16); color: Theme.raised; clip: true
        Icon { anchors.centerIn: parent; source: "media-album-cover"; mono: true; color: Theme.soft; size: 40 }
        Image { anchors.fill: parent; source: parent.parent.m?.art ?? ""; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(168, 168) }
    }
    Column {
        width: 190
        Label { width: parent.width; text: parent.parent.m?.title || qsTr("Nothing playing"); font.weight: Font.DemiBold }
        Label { width: parent.width; text: parent.parent.m?.artist ?? ""; soft: true }
        Row {
            Button { flat: true; icon: "media-skip-backward"; tip: qsTr("Previous"); onClicked: Services.media.previous() }
            Button { flat: true; icon: Services.media?.playing ? "media-playback-pause" : "media-playback-start"; tip: qsTr("Play or pause"); onClicked: Services.media.toggle() }
            Button { flat: true; icon: "media-skip-forward"; tip: qsTr("Next"); onClicked: Services.media.next() }
        }
    }
}
