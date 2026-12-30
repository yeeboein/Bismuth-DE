// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Column {
    id: root
    padding: 18
    spacing: 8
    property date shown: new Date()
    readonly property date today: new Date()
    readonly property int first: Qt.locale().firstDayOfWeek
    function step(n) { shown = new Date(shown.getFullYear(), shown.getMonth() + n, 1); }
    Row {
        Label { width: 196; height: 30; text: Qt.locale().toString(root.shown, "MMMM yyyy"); font.weight: Font.DemiBold; scaleBy: 1.1 }
        Button { width: 30; height: 30; flat: true; icon: "go-previous"; iconSize: 16; tip: qsTr("Month before"); onClicked: root.step(-1) }
        Button { width: 30; height: 30; flat: true; icon: "go-next"; iconSize: 16; tip: qsTr("Month after"); onClicked: root.step(1) }
    }
    Grid {
        columns: 7
        Repeater { model: 7; Label { required property int index; width: 36; height: 24; horizontalAlignment: Text.AlignHCenter; soft: true; scaleBy: 0.85; text: Qt.locale().dayName((root.first + index) % 7, Locale.NarrowFormat) } }
        Repeater {
            model: 42
            Rectangle {
                required property int index
                readonly property date day: { const f = new Date(root.shown.getFullYear(), root.shown.getMonth(), 1); return new Date(f.getFullYear(), f.getMonth(), 1 - (f.getDay() - root.first + 7) % 7 + index); }
                readonly property bool now: day.toDateString() === root.today.toDateString()
                width: 36; height: 30; radius: Theme.inner(8)
                color: now ? Theme.accent : "transparent"
                Label { anchors.centerIn: parent; text: parent.day.getDate(); color: parent.now ? Theme.onAccent : Theme.text; opacity: parent.day.getMonth() === root.shown.getMonth() ? 1 : 0.35 }
            }
        }
    }
}
