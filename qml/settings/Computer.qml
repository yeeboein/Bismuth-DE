// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// Hardware and system settings are KDE's own pages, opened one at a time.
Column {
    spacing: 18
    readonly property var groups: [
        { name: qsTr("Connections"), items: [["kcm_networkmanagement", qsTr("Network and VPN"), "network-wireless"], ["kcm_bluetooth", qsTr("Bluetooth"), "network-bluetooth"], ["kcm_kdeconnect", qsTr("Phone (KDE Connect)"), "smartphone"], ["kcm_printer_manager", qsTr("Printers"), "printer"]] },
        { name: qsTr("Screen and sound"), items: [["kcm_kscreen", qsTr("Displays"), "video-display"], ["kcm_nightlight", qsTr("Night light"), "redshift-status-on"], ["kcm_pulseaudio", qsTr("Sound"), "audio-volume-high"], ["kcm_powerdevilprofilesconfig", qsTr("Power and sleep"), "system-suspend"]] },
        { name: qsTr("Input"), items: [["kcm_keyboard", qsTr("Keyboard"), "input-keyboard"], ["kcm_keys", qsTr("Shortcuts"), "configure-shortcuts"], ["kcm_mouse", qsTr("Mouse"), "input-mouse"], ["kcm_touchpad", qsTr("Touchpad"), "input-touchpad"], ["kcm_tablet", qsTr("Drawing tablet"), "input-tablet"], ["kcm_gamecontroller", qsTr("Game controllers"), "input-gamepad"], ["kcm_virtualkeyboard", qsTr("On-screen keyboard"), "input-keyboard-virtual"]] },
        { name: qsTr("Windows and workspaces"), items: [["kcm_kwin_virtualdesktops", qsTr("Workspaces"), "virtual-desktops"], ["kcm_kwinrules", qsTr("Window rules"), "window"], ["kcm_kwin_effects", qsTr("Effects"), "draw-star"], ["kcm_kwinoptions", qsTr("Window behaviour"), "window"], ["kcm_kwinscreenedges", qsTr("Screen edges"), "view-fullscreen"], ["kcm_activities", qsTr("Activities"), "activities"]] },
        { name: qsTr("System"), items: [["kcm_users", qsTr("Users"), "user"], ["kcm_clock", qsTr("Date and time"), "clock"], ["kcm_regionandlang", qsTr("Region and language"), "globe"], ["kcm_componentchooser", qsTr("Default apps"), "favorite"], ["kcm_autostart", qsTr("Autostart"), "media-playback-start"], ["kcm_access", qsTr("Accessibility"), "accessibility"], ["kcm_device_automounter", qsTr("USB drives"), "drive-removable-media-usb"], ["kcm_cursortheme", qsTr("Mouse pointer"), "input-mouse"], ["kcm_about-distro", qsTr("About this computer"), "documentinfo"]] }]
    Label { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("These pages belong to KDE and open in a window of their own. Undo here doesn't cover them; each has its own Reset.") }
    Repeater {
        model: parent.groups
        Card {
            id: card
            required property var modelData
            title: modelData.name
            Item {
                width: parent.width; height: flow.height + 20
                Flow {
                    id: flow
                    x: 10; y: 10; width: parent.width - 20
                    Repeater {
                        model: card.modelData.items
                        Rectangle {
                            id: it
                            required property var modelData
                            width: Math.floor(flow.width / 2); height: 44; radius: Theme.inner(10)
                            color: area.containsMouse ? Theme.hover : "transparent"
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: modelData[1]
                            Keys.onReturnPressed: Launcher.kdeSettings(modelData[0])
                            Keys.onSpacePressed: Launcher.kdeSettings(modelData[0])
                            Icon { x: 12; anchors.verticalCenter: parent.verticalCenter; source: it.modelData[2]; mono: true; size: 20 }
                            Label { x: 46; anchors.verticalCenter: parent.verticalCenter; text: it.modelData[1] }
                            MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: Launcher.kdeSettings(it.modelData[0]) }
                            FocusRing { }
                        }
                    }
                }
            }
        }
    }
    Button { text: qsTr("Everything in KDE's System Settings"); icon: "configure"; onClicked: Launcher.app("systemsettings.desktop") }
    Label { text: qsTr("Bismuth %1").arg(appVersion); soft: true; scaleBy: 0.9 }
}
