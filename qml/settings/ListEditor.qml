// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// An ordered list: move things up and down, take them out, add more.
Column {
    id: root
    property string key
    property var items: []
    signal edited(var items)
    spacing: 4
    property var options: []         // what may be in it; empty for apps
    property var labels: []
    readonly property bool apps: key === "dockPinned"
    function info(v) { const i = apps ? Launcher.info(v) : null; return apps ? { text: i.name || v, icon: i.icon || "application-x-executable" } : { text: labels[options.indexOf(v)] ?? v, icon: "" }; }
    function move(i, by) { const n = [...items], t = i + by; if (t < 0 || t >= n.length) return; [n[i], n[t]] = [n[t], n[i]]; edited(n); }
    Repeater {
        model: root.items
        Rectangle {
            id: row
            required property string modelData
            required property int index
            readonly property var i: root.info(modelData)
            width: root.width; height: 40; radius: Theme.radiusInner; color: Theme.raised
            Icon { id: pic; visible: row.i.icon !== ""; x: 10; anchors.verticalCenter: parent.verticalCenter; source: row.i.icon; size: 24 }
            Label { x: pic.visible ? 44 : 14; anchors.verticalCenter: parent.verticalCenter; text: row.i.text }
            Row {
                anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                Button { width: 32; height: 32; flat: true; icon: "go-up"; iconSize: 16; enabled: row.index > 0; tip: qsTr("Move %1 up").arg(row.i.text); onClicked: root.move(row.index, -1) }
                Button { width: 32; height: 32; flat: true; icon: "go-down"; iconSize: 16; enabled: row.index < root.items.length - 1; tip: qsTr("Move %1 down").arg(row.i.text); onClicked: root.move(row.index, 1) }
                Button { width: 32; height: 32; flat: true; icon: "window-close"; iconSize: 14; tip: qsTr("Remove %1").arg(row.i.text); onClicked: root.edited(root.items.filter((v, n) => n !== row.index)) }
            }
        }
    }
    Field {
        visible: !root.apps && root.options.length === 0
        width: 300; placeholder: qsTr("Add…")
        onAccepted: if (text.trim()) { root.edited([...root.items, text.trim()]); text = ""; }
    }
    Picker {
        visible: root.apps || root.options.length > 0
        name: qsTr("Add"); text: qsTr("Add…"); icon: "list-add"
        options: () => (root.apps ? Finder.allApps().map(a => ({ text: a.title, value: a.value })) : root.options.map((o, i) => ({ text: root.labels[i], value: o }))).filter(o => !root.items.includes(o.value))
        onPicked: v => root.edited([...root.items, v])
    }
}
