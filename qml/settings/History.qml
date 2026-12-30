// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Card {
    id: root
    property var list: Config.history()
    Connections { target: Config; function onHistoryChanged() { root.list = Config.history(); } }
    function show(v) {
        if (v === null || v === undefined) return qsTr("default");
        const s = typeof v === "object" ? JSON.stringify(v) : v === true ? qsTr("on") : v === false ? qsTr("off") : String(v);
        return s.length > 40 ? s.slice(0, 40) + "…" : s;
    }
    Label { visible: root.list.length === 0; padding: 20; text: qsTr("Nothing has been changed yet."); soft: true }
    Repeater {
        model: root.list
        Item {
            id: row
            required property var modelData
            required property int index
            width: parent.width; height: 58
            Rectangle { visible: row.index > 0; x: 18; width: parent.width - 36; height: 1; color: Theme.line }
            Column {
                anchors { left: parent.left; leftMargin: 18; right: back.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                Label { width: parent.width; text: row.modelData.label }
                Label {
                    width: parent.width; soft: true; scaleBy: 0.9
                    readonly property var keys: Object.keys(row.modelData.after ?? {})
                    text: Qt.formatDateTime(new Date(row.modelData.time * (row.modelData.time < 1e12 ? 1000 : 1)), "ddd d MMM HH:mm") + (keys.length === 1 ? "   " + root.show(row.modelData.before[keys[0]]) + "  →  " + root.show(row.modelData.after[keys[0]]) : "")
                }
            }
            Button { id: back; anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter } height: 32; text: qsTr("Undo this"); onClicked: Config.undo(row.modelData.id) }
        }
    }
}
