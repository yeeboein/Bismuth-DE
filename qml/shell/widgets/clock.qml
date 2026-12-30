// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Column {
    id: clock
    padding: 22
    property date now: new Date()
    Timer { interval: 60000 - clock.now.getSeconds() * 1000; running: true; repeat: true; onTriggered: clock.now = new Date() }
    Label { text: Qt.formatTime(parent.now, Config.clock24 ? "HH:mm" : "h:mm ap"); font.pointSize: 44; font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
    Label { text: Qt.locale().toString(parent.now, "dddd d MMMM"); soft: true; scaleBy: 1.2 }
}
