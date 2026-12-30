// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.volume

QtObject {
    id: root
    readonly property var sink: PreferredDevice.sink
    readonly property var source: PreferredDevice.source
    readonly property real volume: sink ? sink.volume / PulseAudio.NormalVolume : 0
    readonly property bool muted: sink ? sink.muted : true
    readonly property bool micMuted: source ? source.muted : true
    readonly property string icon: muted || volume <= 0 ? "audio-volume-muted" : volume < 0.34 ? "audio-volume-low" : volume < 0.67 ? "audio-volume-medium" : "audio-volume-high"
    readonly property var sinks: SinkModel { }
    readonly property var streams: SinkInputModel { }
    readonly property var recorders: SourceOutputModel { }

    // Who is listening: [{ name, call }]
    property var micUsers: []
    readonly property Instantiator watch: Instantiator {
        model: root.recorders
        delegate: QtObject {
            required property var model
            readonly property var stream: model.PulseObject
            readonly property string app: stream?.client?.name ?? stream?.name ?? ""
            readonly property var props: stream?.properties ?? ({})
            readonly property string role: String(props["media.role"] ?? props["media.category"] ?? "")
            onAppChanged: root.count()
        }
        onObjectAdded: root.count()
        onObjectRemoved: Qt.callLater(root.count)
    }
    readonly property var callApps: /discord|teams|zoom|skype|signal|telegram|slack|element|webex|jitsi|whatsapp|mumble|teamspeak|vesktop|linphone|webrtc/i
    function count() {
        const out = [];
        for (let i = 0; i < watch.count; i++) {
            const o = watch.objectAt(i);
            // Volume meters listen too, all the time; they aren't anybody.
            if (!o || !o.app || /plasma|pavucontrol|peak detect|bismuth|kwin/i.test(o.app)) continue;
            out.push({ name: o.app, call: /phone|communication/i.test(o.role) || callApps.test(o.app) });
        }
        micUsers = out;
    }
    function setVolume(v) {
        if (!sink) return;
        sink.muted = v <= 0;
        sink.volume = Math.round(v * PulseAudio.NormalVolume);
    }
    function setMuted(m) { if (sink) sink.muted = m; }
    function setMicMuted(m) { if (source) source.muted = m; }
    function volumeOf(o) { return o ? o.volume / PulseAudio.NormalVolume : 0; }
    function setVolumeOf(o, v) { o.volume = Math.round(v * PulseAudio.NormalVolume); }
}
