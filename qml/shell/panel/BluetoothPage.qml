// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

SubPage {
    id: page
    readonly property var blue: Services.bluetooth
    title: qsTr("Bluetooth")
    extra: Switch { name: qsTr("Bluetooth"); checked: page.blue?.enabled ?? false; onToggled: on => page.blue.setEnabled(on) }
    Repeater {
        model: (page.blue?.devices ?? []).filter(d => d.paired).sort((a, b) => b.connected - a.connected)
        Line {
            required property var modelData
            icon: modelData.icon || "network-bluetooth"
            text: modelData.name
            on: modelData.connected
            detail: modelData.connected ? (modelData.battery ? modelData.battery.percentage + "%" : qsTr("Connected")) : ""
            onClicked: page.blue.toggle(modelData)
        }
    }
    Label { visible: !(page.blue?.available ?? false); text: qsTr("No Bluetooth adapter was found."); soft: true }
    Line { icon: "list-add"; text: qsTr("Add a device"); onClicked: { page.done(); page.blue.add(); } }
}
