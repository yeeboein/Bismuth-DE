// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Qt.labs.folderlistmodel
import org.bismuth

GridView {
    id: grid
    anchors { fill: parent; margins: 20; topMargin: Config.pillGap + Config.pillHeight + 20; bottomMargin: Config.dockSize + 60 }
    flow: GridView.FlowTopToBottom
    cellWidth: 104; cellHeight: 108
    interactive: false
    focus: true
    currentIndex: -1
    model: FolderListModel { folder: System.desktopFolder; showDirsFirst: true }
    Keys.onReturnPressed: if (currentItem) currentItem.open()
    delegate: Rectangle {
        id: cell
        required property int index
        required property string fileName
        required property url fileUrl
        required property bool fileIsDir
        width: 98; height: 102
        radius: Theme.radiusInner
        color: GridView.isCurrentItem ? Qt.alpha(Theme.accent, 0.35) : hover.hovered ? Qt.alpha(Theme.hover, 0.5) : "transparent"
        function open() { Launcher.open(fileUrl); }
        Icon { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 8 } size: 48; source: cell.fileIsDir ? "folder" : System.iconFor(cell.fileUrl) }
        Label {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 5 }
            height: 38
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignTop
            text: cell.fileName.replace(/\.desktop$/, "")
            wrapMode: Text.Wrap; maximumLineCount: 2; scaleBy: 0.9
            style: Text.Outline; styleColor: Qt.alpha(Theme.bg, 0.7)
        }
        HoverHandler { id: hover }
        TapHandler { onTapped: grid.currentIndex = cell.index; onDoubleTapped: cell.open() }
        Drag.active: drag.active
        Drag.dragType: Drag.Automatic
        Drag.mimeData: ({ "text/uri-list": fileUrl.toString() })
        DragHandler { id: drag; target: null }
    }
}
