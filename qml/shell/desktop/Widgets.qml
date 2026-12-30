// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "../services"

// Widgets sit where you put them, in fractions of the screen. While arranging: drag, or use the arrow keys; Delete removes.
Item {
    id: root
    property bool editing: false
    readonly property var kinds: ({
        clock: qsTr("Clock"), calendar: qsTr("Calendar"), system: qsTr("System"), music: qsTr("Music"), notes: qsTr("Notes"), projects: qsTr("Projects"), weather: qsTr("Weather")
    })
    function change(i, values) {
        const all = JSON.parse(JSON.stringify(Config.widgetLayout));
        values ? Object.assign(all[i], values) : all.splice(i, 1);
        Config.set("widgetLayout", all);
    }
    Repeater {
        model: Config.widgetLayout
        delegate: Panel {
            id: card
            required property var modelData
            required property int index
            x: Math.max(0, Math.min(root.width - width, modelData.x * root.width))
            y: Math.max(0, Math.min(root.height - height, modelData.y * root.height))
            width: view.item?.implicitWidth ?? 220
            height: view.item?.implicitHeight ?? 120
            border { width: root.editing ? 2 : 1; color: root.editing ? Theme.accentText : Theme.line }
            activeFocusOnTab: root.editing
            Keys.enabled: root.editing
            Keys.onPressed: e => {
                const s = 0.01, d = { [Qt.Key_Left]: [-s, 0], [Qt.Key_Right]: [s, 0], [Qt.Key_Up]: [0, -s], [Qt.Key_Down]: [0, s] }[e.key];
                if (d) root.change(index, { x: modelData.x + d[0], y: modelData.y + d[1] });
                else if (e.key === Qt.Key_Delete) root.change(index, null);
            }
            // Your own widgets: ~/.local/share/bismuth/widgets/NAME.qml
            Loader { id: view; source: root.kinds[card.modelData.type] ? "../widgets/" + card.modelData.type + ".qml" : "file://" + System.dataFolder + "/bismuth/widgets/" + card.modelData.type + ".qml"; enabled: !root.editing }
            DragHandler { enabled: root.editing; onActiveChanged: if (!active) root.change(card.index, { x: card.x / root.width, y: card.y / root.height }) }
            Button { visible: root.editing; anchors { right: parent.right; top: parent.top; margins: -10 } width: 28; height: 28; radius: 14; icon: "window-close"; iconSize: 14; tip: qsTr("Remove"); onClicked: root.change(card.index, null) }
        }
    }
    Panel {
        visible: root.editing
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Config.dockSize + 80 }
        width: bar.implicitWidth + 24; height: bar.implicitHeight + 24
        color: Theme.bg
        Row {
            id: bar
            anchors.centerIn: parent
            spacing: 6
            Repeater {
                model: [...Object.keys(root.kinds), ...System.ownWidgets]
                Button { required property string modelData; text: root.kinds[modelData] ?? modelData; icon: "list-add"; onClicked: Config.set("widgetLayout", [...Config.widgetLayout, { type: modelData, x: 0.4, y: 0.35 }]) }
            }
            Button { primary: true; text: qsTr("Done"); onClicked: Services.editWidgets = false }
        }
    }
}
