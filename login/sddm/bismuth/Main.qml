// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import SddmComponents as Sddm

// Runs before anyone has logged in, so it can't read your settings: "Login and boot screens" in Bismuth Settings
// writes your accent, corners and wallpaper into theme.conf.user.
Rectangle {
    id: root
    width: 1280
    height: 800
    readonly property bool dark: config.scheme !== "light"
    readonly property color accent: config.accent
    function tone(s, l) { return Qt.hsla(Math.max(0, accent.hslHue), Math.min(1, accent.hslSaturation * 1.2) * s, l, 1); }
    readonly property color bg: dark ? tone(0.16, 0.085) : tone(0.24, 0.945)
    readonly property color raised: dark ? tone(0.14, 0.185) : tone(0.2, 0.895)
    readonly property color line: dark ? tone(0.12, 0.27) : tone(0.16, 0.8)
    readonly property color ink: dark ? tone(0.12, 0.93) : tone(0.25, 0.12)
    readonly property color soft: dark ? tone(0.09, 0.68) : tone(0.13, 0.36)
    readonly property color onAccent: accent.hslLightness > 0.45 ? tone(0.3, 0.07) : "white"
    readonly property int corner: Math.round(Number(config.corner) * 0.65)
    property int session: sessionModel.lastIndex
    color: bg

    component Txt: Text { color: root.ink; font.family: config.font; font.pointSize: 11 }
    component Chip: Rectangle {
        id: chip
        property alias label: t.text
        signal clicked
        height: 36; width: t.implicitWidth + 28; radius: root.corner
        color: area.containsMouse || activeFocus ? root.line : Qt.alpha(root.raised, 0.85)
        border { width: activeFocus ? 2 : 0; color: root.accent }
        activeFocusOnTab: true
        Keys.onReturnPressed: clicked()
        Keys.onSpacePressed: clicked()
        Accessible.role: Accessible.Button
        Accessible.name: label
        Txt { id: t; anchors.centerIn: parent }
        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: chip.clicked() }
    }

    Image {
        anchors.fill: parent
        source: config.background
        fillMode: Image.PreserveAspectCrop
        Rectangle { anchors.fill: parent; color: root.bg; opacity: 0.45 }
    }
    Column {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: parent.height * 0.13 }
        Txt { id: date; anchors.horizontalCenter: parent.horizontalCenter; font.pointSize: 17 }
        Txt { id: clock; anchors.horizontalCenter: parent.horizontalCenter; font.pointSize: 72; font.weight: Font.DemiBold }
        Timer {
            interval: 1000; repeat: true; running: true; triggeredOnStart: true
            onTriggered: { const n = new Date(); clock.text = Qt.formatTime(n, "HH:mm"); date.text = Qt.locale().toString(n, "dddd d MMMM"); }
        }
    }
    Column {
        anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.verticalCenter; verticalCenterOffset: parent.height * 0.15 }
        spacing: 14
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 10
            visible: userModel.count > 0 && userModel.count < 8
            Repeater {
                model: userModel
                Chip {
                    required property string name
                    required property string realName
                    required property int index
                    Component.onCompleted: if (!user.text && index === 0) user.text = name
                    label: realName || name
                    border { width: user.text === name ? 2 : 0; color: root.accent }
                    onClicked: { user.text = name; password.forceActiveFocus(); }
                }
            }
        }
        component Box: Rectangle {
            width: 300; height: 42; radius: root.corner; color: Qt.alpha(root.raised, 0.9)
            border { width: children[0].activeFocus ? 2 : 1; color: children[0].activeFocus ? root.accent : root.line }
        }
        Box {
            visible: !(userModel.count > 0 && userModel.count < 8)
            TextInput {
                id: user
                anchors { fill: parent; margins: 12 }
                verticalAlignment: TextInput.AlignVCenter
                color: root.ink; font.family: config.font; font.pointSize: 11
                text: userModel.lastUser
                KeyNavigation.tab: password
                Accessible.name: qsTr("User name")
                Txt { anchors.verticalCenter: parent.verticalCenter; visible: !user.text; text: qsTr("Name"); color: root.soft }
            }
        }
        Box {
            TextInput {
                id: password
                anchors { fill: parent; margins: 12 }
                verticalAlignment: TextInput.AlignVCenter
                color: root.ink; font.family: config.font; font.pointSize: 11
                echoMode: TextInput.Password
                focus: true
                onAccepted: sddm.login(user.text, text, root.session)
                Accessible.name: qsTr("Password")
                Txt { anchors.verticalCenter: parent.verticalCenter; visible: !password.text; text: qsTr("Password"); color: root.soft }
            }
        }
        Rectangle {
            width: 300; height: 42; radius: root.corner; color: root.accent
            Txt { anchors.centerIn: parent; text: qsTr("Log in"); color: root.onAccent; font.weight: Font.DemiBold }
            MouseArea { anchors.fill: parent; onClicked: sddm.login(user.text, password.text, root.session) }
        }
        Txt { id: problem; anchors.horizontalCenter: parent.horizontalCenter; color: root.dark ? "#f08a8d" : "#b3261e"; text: keyboard.capsLock ? qsTr("Caps Lock is on") : "" }
    }
    Row {
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; margins: 28 }
        spacing: 10
        Repeater {
            id: sessions
            model: sessionModel
            Chip { required property string name; required property int index; label: name; border { width: root.session === index ? 2 : 0; color: root.accent } onClicked: root.session = index }
        }
        Item { width: 20; height: 1 }
        Chip { label: qsTr("Sleep"); visible: sddm.canSuspend; onClicked: sddm.suspend() }
        Chip { label: qsTr("Restart"); visible: sddm.canReboot; onClicked: sddm.reboot() }
        Chip { label: qsTr("Shut down"); visible: sddm.canPowerOff; onClicked: sddm.powerOff() }
    }
    Connections {
        target: sddm
        function onLoginFailed() { problem.text = qsTr("Wrong password"); password.text = ""; password.forceActiveFocus(); }
    }
    Component.onCompleted: password.forceActiveFocus()
}
