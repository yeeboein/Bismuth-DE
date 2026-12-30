// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.plasma.private.mpris as Mpris

// What is playing, with its buttons.
Panel {
    id: root
    readonly property var player: model.currentPlayer
    visible: player !== null && player.canControl && player.track !== ""
    implicitWidth: 320
    implicitHeight: 72
    Mpris.Mpris2Model { id: model }
    Image {
        id: art
        x: 10; anchors.verticalCenter: parent.verticalCenter
        width: 52; height: 52
        source: root.player?.artUrl ?? ""
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(104, 104)
    }
    Column {
        anchors { left: art.right; leftMargin: 12; right: keys.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        Label { width: parent.width; text: root.player?.track ?? ""; font.weight: Font.DemiBold }
        Label { width: parent.width; text: root.player?.artist ?? ""; soft: true; scaleBy: 0.9 }
    }
    Row {
        id: keys
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        Button { flat: true; icon: "media-skip-backward"; tip: qsTr("Previous"); onClicked: root.player.Previous() }
        Button { flat: true; icon: root.player?.playbackStatus === Mpris.PlaybackStatus.Playing ? "media-playback-pause" : "media-playback-start"; tip: qsTr("Play or pause"); onClicked: root.player.PlayPause() }
        Button { flat: true; icon: "media-skip-forward"; tip: qsTr("Next"); onClicked: root.player.Next() }
    }
}
