// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.networkmanagement as NM

QtObject {
    id: root
    readonly property bool enabled: connections.wirelessEnabled
    readonly property bool hasWifi: devices.wirelessDeviceAvailable
    readonly property string icon: status.connectionIcon || "network-offline"
    readonly property string name: wifi.wifiSSID || (state.activeConnections ? qsTr("Connected") : qsTr("Not connected"))
    readonly property bool scanning: handler.scanning
    property string error: ""

    readonly property var list: NM.AppletProxyModel { sourceModel: NM.NetworkModel { } }
    readonly property var connections: NM.EnabledConnections { }
    readonly property var devices: NM.AvailableDevices { }
    readonly property var status: NM.ConnectionIcon { }
    readonly property var state: NM.NetworkStatus { }
    readonly property var wifi: NM.WirelessStatus { }
    readonly property var handler: NM.Handler { onConnectionActivationFailed: (path, message) => root.error = message }

    function setEnabled(on) { handler.enableWireless(on); }
    function scan() { handler.requestScan(); }
    function on(row) { return row.ConnectionState === NM.Enums.Activated; }
    function busy(row) { return row.ConnectionState === NM.Enums.Activating; }
    function needsPassword(row) { return !row.Uuid && row.SecurityType > NM.Enums.NoneSecurity && row.SecurityType !== NM.Enums.OWE; }
    function toggle(row, password) {
        error = "";
        if (on(row) || busy(row)) handler.deactivateConnection(row.ConnectionPath, row.DevicePath);
        else if (row.Uuid) handler.activateConnection(row.ConnectionPath, row.DevicePath, row.SpecificPath);
        else handler.addAndActivateConnection(row.DevicePath, row.SpecificPath, password ?? "");
    }
}
