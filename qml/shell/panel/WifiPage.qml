// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

SubPage {
    id: page
    readonly property var net: Services.network
    title: qsTr("Wi-Fi")
    extra: [
        Button { flat: true; icon: "configure"; tip: qsTr("Network settings"); onClicked: { page.done(); Launcher.kdeSettings("kcm_networkmanagement"); } },
        Switch { anchors.verticalCenter: parent.verticalCenter; name: qsTr("Wi-Fi"); checked: page.net?.enabled ?? false; onToggled: on => page.net.setEnabled(on) }
    ]
    Component.onCompleted: net?.scan()
    property string asking: ""
    Label { visible: (page.net?.error ?? "") !== ""; width: parent.width; wrapMode: Text.Wrap; text: page.net?.error ?? ""; color: Theme.bad }
    Repeater {
        model: page.net?.list ?? null
        Column {
            id: row
            required property var model
            width: parent.width
            Line {
                icon: row.model.ConnectionIcon ?? "network-wireless"
                text: row.model.ItemUniqueName ?? row.model.Name ?? ""
                detail: page.net.on(row.model) ? qsTr("Connected") : page.net.busy(row.model) ? qsTr("Connecting…") : row.model.Uuid ? qsTr("Saved") : ""
                on: page.net.on(row.model)
                onClicked: {
                    if (page.net.needsPassword(row.model)) { page.asking = page.asking === text ? "" : text; if (page.asking) password.forceActiveFocus(); }
                    else page.net.toggle(row.model);
                }
            }
            Row {
                visible: page.asking !== "" && page.asking === (row.model.ItemUniqueName ?? "")
                x: 46; spacing: 8; height: visible ? 48 : 0
                Field { id: password; secret: true; placeholder: qsTr("Password"); width: row.width - 46 - join.width - 8; onAccepted: join.clicked() }
                Button { id: join; primary: true; text: qsTr("Join"); enabled: password.text.length > 0; onClicked: { page.net.toggle(row.model, password.text); page.asking = ""; password.text = ""; } }
            }
        }
    }
    Label { visible: !(page.net?.hasWifi ?? false); text: qsTr("This computer has no Wi-Fi adapter that works."); soft: true; width: parent.width; wrapMode: Text.Wrap }
}
