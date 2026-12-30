// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.mpris

QtObject {
    id: root
    readonly property Mpris2Model model: Mpris2Model { }
    readonly property var player: model.currentPlayer
    readonly property bool active: player !== null && (player.playbackStatus === PlaybackStatus.Playing || player.playbackStatus === PlaybackStatus.Paused) && title !== ""
    readonly property bool playing: player !== null && player.playbackStatus === PlaybackStatus.Playing
    readonly property string title: player?.track ?? ""
    readonly property string artist: player?.artist ?? ""
    readonly property string art: player?.artUrl ?? ""
    readonly property string app: player?.identity ?? ""
    readonly property real length: player?.length ?? 0      // microseconds
    readonly property real position: player?.position ?? 0
    function toggle() { player?.PlayPause(); }
    function next() { player?.Next(); }
    function previous() { player?.Previous(); }
    function seek(fraction) { if (player) player.position = fraction * length; }
    function refresh() { player?.updatePosition(); }
    function raise() { player?.Raise(); }
}
