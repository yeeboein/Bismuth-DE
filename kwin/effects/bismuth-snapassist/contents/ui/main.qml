// SPDX-License-Identifier: GPL-3.0-or-later
// Snap a window to one half of the screen and the other windows appear in the other half: pick one to fill it.
// Arrows and Enter work too. Escape, or clicking anywhere else, leaves the half empty.
import QtQuick
import org.kde.kwin
import org.bismuth as B

SceneEffect {
    id: effect
    property var snapped: null
    property string side: ""          // the free side
    property var free: Qt.rect(0, 0, 0, 0)
    property var skip: null           // the window we just placed ourselves

    function near(a, b) { return Math.abs(a - b) <= 3; }

    function look(w) {
        if (w.move || w.resize || !w.normalWindow || w.fullScreen || effect.visible) return;
        const a = Workspace.clientArea(Workspace.MaximizeArea, w.output, Workspace.currentDesktop), g = w.frameGeometry, half = a.width / 2;
        const full = near(g.y, a.y) && near(g.height, a.height) && near(g.width, half);
        const now = full && near(g.x, a.x) ? "right" : full && near(g.x, a.x + half) ? "left" : "";
        const was = sides[w.internalId] ?? "";
        sides[w.internalId] = now;
        if (!now || now === was || w === effect.skip || w !== Workspace.activeWindow) return;
        const others = candidates(w);
        if (!others.length) return;
        // Someone already sits in the other half.
        if (others.some(o => sides[o.internalId] && sides[o.internalId] !== now)) return;
        effect.snapped = w;
        effect.side = now;
        effect.free = Qt.rect(now === "left" ? a.x : a.x + half, a.y, half, a.height);
        effect.visible = true;
    }
    property var sides: ({})

    function candidates(not) {
        return Workspace.stackingOrder.filter(w => w !== not && w.normalWindow && !w.skipTaskbar && !w.minimized && w.resizeable && w.output === not.output
            && (w.onAllDesktops || w.desktops.includes(Workspace.currentDesktop))).reverse();
    }
    function fill(w) {
        effect.skip = w;
        w.setMaximize(false, false);
        w.frameGeometry = effect.free;
        sides[w.internalId] = effect.side === "left" ? "right" : "left";
        Workspace.activeWindow = w;
        effect.skip = null;
        effect.visible = false;
    }
    function watch(w) {
        w.interactiveMoveResizeFinished.connect(() => Qt.callLater(look, w));
        w.frameGeometryChanged.connect(() => Qt.callLater(look, w));
    }

    Component.onCompleted: Workspace.windows.forEach(watch)
    Connections {
        target: Workspace
        function onWindowAdded(w) { effect.watch(w); }
        function onWindowRemoved(w) { delete effect.sides[w.internalId]; if (w === effect.snapped) effect.visible = false; }
        function onCurrentDesktopChanged() { effect.visible = false; }
    }

    delegate: Item {
        id: view
        readonly property var output: SceneView.screen
        readonly property bool mine: effect.snapped && output === effect.snapped.output
        readonly property var others: mine ? effect.candidates(effect.snapped) : []
        focus: true
        Keys.onEscapePressed: effect.visible = false
        Keys.onReturnPressed: if (grid.currentIndex >= 0) effect.fill(others[grid.currentIndex])
        Keys.onLeftPressed: grid.moveCurrentIndexLeft()
        Keys.onRightPressed: grid.moveCurrentIndexRight()
        Keys.onUpPressed: grid.moveCurrentIndexUp()
        Keys.onDownPressed: grid.moveCurrentIndexDown()

        DesktopBackground {
            anchors.fill: parent
            activity: Workspace.currentActivity
            desktop: Workspace.currentDesktop
            outputName: view.output.name
        }
        TapHandler { onTapped: effect.visible = false }

        WindowThumbnail {
            visible: view.mine
            client: effect.snapped
            x: effect.snapped ? effect.snapped.frameGeometry.x - view.output.geometry.x : 0
            y: effect.snapped ? effect.snapped.frameGeometry.y - view.output.geometry.y : 0
            width: effect.free.width
            height: effect.free.height
        }
        Rectangle {
            visible: view.mine
            x: effect.free.x - view.output.geometry.x + 8
            y: effect.free.y - view.output.geometry.y + 8
            width: effect.free.width - 16
            height: effect.free.height - 16
            radius: B.Theme.radius
            color: B.Theme.panel
            border { width: 1; color: B.Theme.line }

            B.Label { id: title; x: 28; y: 22; text: qsTr("Fill this side with"); font.weight: Font.DemiBold; scaleBy: 1.25 }
            GridView {
                id: grid
                anchors { fill: parent; margins: 20; topMargin: 64 }
                clip: true
                readonly property int across: count > 2 ? 2 : 1
                cellWidth: width / across
                cellHeight: Math.min(cellWidth * 0.62 + 44, height)
                model: view.others
                currentIndex: 0
                delegate: Item {
                    id: cell
                    required property var modelData
                    required property int index
                    width: grid.cellWidth
                    height: grid.cellHeight
                    Rectangle {
                        anchors { fill: parent; margins: 6 }
                        radius: B.Theme.radiusInner
                        color: GridView.isCurrentItem || hover.hovered ? B.Theme.hover : "transparent"
                        border { width: grid.currentIndex === cell.index ? 2 : 0; color: B.Theme.accentText }
                        WindowThumbnail {
                            id: thumb
                            readonly property real k: Math.min((parent.width - 24) / cell.modelData.width, (parent.height - 56) / cell.modelData.height)
                            client: cell.modelData
                            width: cell.modelData.width * k
                            height: cell.modelData.height * k
                            anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 12 }
                        }
                        Row {
                            anchors { bottom: parent.bottom; bottomMargin: 10; horizontalCenter: parent.horizontalCenter }
                            spacing: 8
                            B.Icon { source: cell.modelData.icon; size: 20 }
                            B.Label { text: cell.modelData.caption; width: Math.min(implicitWidth, cell.width - 90) }
                        }
                        HoverHandler { id: hover; onHoveredChanged: if (hovered) grid.currentIndex = cell.index }
                        TapHandler { onTapped: effect.fill(cell.modelData) }
                    }
                }
            }
        }
    }
}
