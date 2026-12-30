// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.battery
import org.kde.plasma.private.batterymonitor
import org.bismuth

QtObject {
    id: root
    readonly property BatteryControlModel battery: BatteryControlModel { }
    readonly property InhibitionControl inhibition: InhibitionControl { isSilent: true }
    readonly property PowerProfilesControl profiles: PowerProfilesControl { isSilent: true }
    readonly property bool hasBattery: battery.hasInternalBatteries
    readonly property int percent: battery.percent
    readonly property bool charging: battery.pluggedIn
    readonly property string icon: "battery-" + String(Math.round(percent / 10) * 10).padStart(3, "0") + (charging ? "-charging" : "")
    readonly property string left: {
        const m = Math.round(battery.smoothedRemainingMsec / 60000);
        return m > 0 && m < 6000 ? qsTr("%1 h %2 min").arg(Math.floor(m / 60)).arg(m % 60) : "";
    }
    readonly property bool awake: inhibition.isManuallyInhibited
    function setAwake(on) { on ? inhibition.inhibit(qsTr("Stay awake is on")) : inhibition.uninhibit(); }
}
