// SPDX-License-Identifier: GPL-3.0-or-later
// KDE's screen locker loads this. It shows Bismuth's lock screen or, if you chose that, KDE's own.
import QtQuick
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
    onClearPassword: view.item?.clearPassword()

    readonly property url kdes: System.locate("plasma/shells/org.kde.plasma.desktop/contents/lockscreen/LockScreen.qml")
    Loader {
        id: view
        anchors.fill: parent
        focus: true
        source: Config.lockStyle === "kde" && String(root.kdes) ? root.kdes : Qt.resolvedUrl("BismuthLock.qml")
        onStatusChanged: if (status === Loader.Error && source === root.kdes) source = Qt.resolvedUrl("BismuthLock.qml");   // never lock you out
        onLoaded: forceActiveFocus()   // the Loader, not the item: that would take the keyboard from the password field
    }
    Binding { target: view.item; property: "viewVisible"; value: root.viewVisible }
    Binding { target: view.item; property: "suspendToRamSupported"; value: root.suspendToRamSupported }
    Binding { target: view.item; property: "suspendToDiskSupported"; value: root.suspendToDiskSupported }
    Connections {
        target: view.item
        function onSuspendToRam() { root.suspendToRam(); }
        function onSuspendToDisk() { root.suspendToDisk(); }
    }
}
