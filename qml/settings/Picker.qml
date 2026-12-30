// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// A drop-down list with a search box, for long lists like fonts.
Button {
    id: root
    property string name
    property var options                // function: [{ text, value, family }]
    signal picked(var value)
    height: 34
    tip: name + ": " + text
    onClicked: { list.all = options(); drop.parent = Window.window.overlay; const p = root.mapToItem(drop.parent, 0, root.height + 6); drop.x = Math.min(p.x, drop.parent.width - drop.width - 12); drop.y = Math.min(p.y, drop.parent.height - drop.height - 12); drop.visible = true; find.text = ""; find.input.forceActiveFocus(); }
    function close() { drop.visible = false; root.forceActiveFocus(); }
    Rectangle {
        id: drop
        visible: false
        width: 300; height: 340
        radius: Theme.radius
        color: Theme.surface
        border { width: 1; color: Theme.line }
        MouseArea { parent: drop.parent; anchors.fill: parent; visible: drop.visible; z: -1; onClicked: root.close() }
        MouseArea { anchors.fill: parent }
        Keys.onEscapePressed: root.close()
        Field { id: find; x: 10; y: 10; width: parent.width - 20; icon: "search"; placeholder: root.name; input.Keys.onDownPressed: list.incrementCurrentIndex(); input.Keys.onUpPressed: list.decrementCurrentIndex(); onAccepted: if (list.currentIndex >= 0) { root.picked(list.model[list.currentIndex].value); root.close(); } }
        ListView {
            id: list
            property var all: []
            anchors { fill: parent; margins: 10; topMargin: 60 }
            clip: true
            model: all.filter(o => o.text.toLowerCase().includes(find.text.toLowerCase()))
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                width: list.width; height: 34; radius: Theme.radiusInner
                color: ListView.isCurrentItem ? Theme.hover : "transparent"
                Label { anchors.verticalCenter: parent.verticalCenter; x: 12; width: parent.width - 24; text: row.modelData.text; font.family: row.modelData.family ?? Theme.font }
                HoverHandler { onHoveredChanged: if (hovered) list.currentIndex = row.index }
                TapHandler { onTapped: { root.picked(row.modelData.value); root.close(); } }
            }
        }
    }
}
