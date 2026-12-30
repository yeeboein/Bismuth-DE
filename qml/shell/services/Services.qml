// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick
import org.bismuth

// KDE's own QML parts do the talking to sound, networks and players. They are private to Plasma and change between
// versions, so each sits in its own file behind a Loader: if one breaks, that part goes quiet and the shell carries on.
Item {
    id: root
    readonly property var audio: audioLoader.item
    readonly property var media: mediaLoader.item
    readonly property var network: networkLoader.item
    readonly property var bluetooth: bluetoothLoader.item
    readonly property var brightness: brightnessLoader.item
    readonly property var power: powerLoader.item
    readonly property var notifications: notificationsLoader.item
    readonly property var desktops: desktopsLoader.item

    component Part: Loader {
        property string name
        source: name + ".qml"
        onStatusChanged: if (status === Loader.Error) Shell.log("Bismuth: " + name + " isn't available on this computer")
    }
    Part { id: audioLoader; name: "Audio" }
    Part { id: mediaLoader; name: "Media" }
    Part { id: networkLoader; name: "Network" }
    Part { id: bluetoothLoader; name: "Bluetooth" }
    Part { id: brightnessLoader; name: "Brightness" }
    Part { id: powerLoader; name: "Power" }
    Part { id: notificationsLoader; name: "Notifications" }
    Part { id: desktopsLoader; name: "Desktops" }

    property bool editWidgets: false
    property int moving: 0       // how many parts are animating right now

    // Timers are Bismuth's own.
    property var timers: []      // { id, name, ends, length }
    property int now: 0          // seconds; ticks only while a timer runs
    property int serial: 0
    signal timerDone(string name)
    readonly property var nextTimer: timers.length ? timers.reduce((a, b) => a.ends < b.ends ? a : b) : null
    readonly property int timeLeft: nextTimer ? Math.max(0, nextTimer.ends - now) : 0
    function seconds() { return Math.floor(Date.now() / 1000); }
    function addTimer(minutes, name) {
        now = seconds();
        const length = Math.max(1, Math.round(minutes * 60));
        timers = [...timers, { id: ++serial, name: name || qsTr("Timer"), ends: now + length, length: length }];
    }
    function removeTimer(id) { timers = timers.filter(t => t.id !== id); }
    function clock(s) {
        const pad = n => String(n).padStart(2, "0"), h = Math.floor(s / 3600);
        return (h ? h + ":" + pad(Math.floor(s / 60) % 60) : Math.floor(s / 60)) + ":" + pad(s % 60);
    }
    Timer {
        interval: 1000; repeat: true; running: root.timers.length > 0
        onTriggered: {
            root.now = root.seconds();
            for (const t of root.timers.filter(t => t.ends <= root.now)) {
                root.removeTimer(t.id);
                root.timerDone(t.name);
                System.notify(qsTr("Time's up"), t.name, "chronometer");
            }
        }
    }
}
