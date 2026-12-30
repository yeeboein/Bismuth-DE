// SPDX-License-Identifier: GPL-3.0-or-later
// KDE's screen locker loads this and does the locking, input grabbing and password checking itself.
// Everything you see is one of the files in styles/, or your own main.qml: see docs/LOCKSCREENS.md.
import QtQuick
import QtQuick.Effects
import org.bismuth

Item {
    id: root

    // Names kscreenlocker looks for
    property bool viewVisible: false
    property bool suspendToRamSupported: false
    property bool suspendToDiskSupported: false
    property string notification
    signal suspendToDisk
    signal suspendToRam
    signal clearPassword
    signal notificationRepeated

    // What a lock screen style gets, as "lock"
    QtObject {
        id: lock
        readonly property string user: kscreenlocker_userName
        readonly property string picture: kscreenlocker_userImage ? "file://" + kscreenlocker_userImage : ""
        readonly property string message: Config.lockMessage
        property string error: ""
        property bool busy: false
        property bool awake: false          // someone touched something
        property date now: new Date()
        readonly property string time: Qt.formatTime(now, Config.clock24 ? "HH:mm" : "h:mm ap")
        readonly property string day: Qt.locale().toString(now, "dddd d MMMM")
        readonly property bool canSleep: root.suspendToRamSupported
        signal wrong
        signal clear
        function unlock(password) {
            if (busy) return;
            error = "";
            busy = true;
            authenticator.respond(password);
        }
        function sleep() { root.suspendToRam(); }
    }

    Connections {
        target: authenticator
        function onFailed(kind) {
            if (kind !== 0) return;   // a fingerprint reader giving up, not a wrong password
            lock.busy = false;
            lock.error = qsTr("Wrong password");
            lock.clear();
            lock.wrong();
            retry.start();
        }
        function onSucceeded() { Qt.quit(); }
        function onInfoMessageChanged() { if (authenticator.infoMessage) lock.error = authenticator.infoMessage; }
        function onErrorMessageChanged() { if (authenticator.errorMessage) lock.error = authenticator.errorMessage; }
        function onPromptForSecretChanged() { lock.busy = false; }
    }
    Timer { id: retry; interval: 1500; onTriggered: authenticator.startAuthenticating() }
    Timer {
        interval: 1000; repeat: true; running: true
        onTriggered: lock.now = new Date()
    }
    Timer { id: idle; interval: 20000; onTriggered: { lock.awake = false; lock.clear(); } }
    function wake() { lock.awake = true; idle.restart(); }
    onClearPassword: lock.clear()
    Component.onCompleted: { authenticator.startAuthenticating(); wake(); }

    // The picture. KDE draws its own wallpaper behind this; ours adds the blur and shade.
    Rectangle { anchors.fill: parent; color: Theme.bg }
    Image {
        id: picture
        anchors.fill: parent
        source: "file://" + (Config.lockWallpaper || Look.wallpaper)
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(width, height)
        asynchronous: false
        visible: Config.lockBlur === 0
    }
    MultiEffect {
        anchors.fill: parent
        visible: Config.lockBlur > 0
        source: picture
        autoPaddingEnabled: false
        blurEnabled: true
        blurMax: 64
        blur: Config.lockBlur / 64
    }
    Rectangle { anchors.fill: parent; color: Look.dark ? "black" : "white"; opacity: Config.lockDim / 100 }

    Loader {
        id: view
        anchors.fill: parent
        focus: true
        property var lock: lock
        readonly property string own: "file://" + System.dataFolder + "/bismuth/lockscreens/" + Config.lockCustom + "/main.qml"
        source: Config.lockStyle === "custom" && Config.lockCustom ? own : Qt.resolvedUrl("styles/" + Config.lockStyle + ".qml")
        onStatusChanged: if (status === Loader.Error) source = Qt.resolvedUrl("styles/center.qml");   // never lock you out
        onLoaded: { item.lock = lock; item.forceActiveFocus(); }
    }
    HoverHandler { onPointChanged: root.wake() }
    Keys.onPressed: e => { root.wake(); e.accepted = false; }
}
