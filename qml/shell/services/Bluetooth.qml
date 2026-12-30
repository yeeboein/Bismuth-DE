// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.bluezqt as Bluez
import org.bismuth

QtObject {
    id: root
    readonly property var manager: Bluez.Manager
    readonly property bool available: manager.adapters.length > 0
    readonly property bool enabled: manager.operational && !manager.bluetoothBlocked && manager.usableAdapter !== null
    readonly property var devices: manager.devices
    readonly property var connected: manager.connectedDevices
    readonly property string name: !enabled ? qsTr("Off") : connected.length === 1 ? connected[0].name : connected.length ? qsTr("%1 connected").arg(connected.length) : qsTr("On")
    function setEnabled(on) {
        manager.bluetoothBlocked = !on;
        for (const a of manager.adapters) a.powered = on;
    }
    function toggle(device) { device.connected ? device.disconnectFromDevice() : device.connectToDevice(); }
    function add() { Launcher.kdeSettings("kcm_bluetooth"); }
}
