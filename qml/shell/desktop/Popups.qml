// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"
import "../panel"

// New notifications, at the edge or corner you chose. The space around them lets clicks through.
Window {
    id: win
    readonly property string where: Config.notifPosition
    readonly property bool below: where.startsWith("bottom")
    readonly property var notices: Services.notifications?.popups ?? null
    color: "transparent"
    width: Config.notifWidth + 24
    height: Math.max(1, list.height + 24)
    visible: Config.notifPopups && (Services.notifications?.waiting ?? 0) > 0
    LayerShell.Window.scope: "bismuth-notifications"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: (where.endsWith("right") ? LayerShell.Window.AnchorRight : where.endsWith("left") ? LayerShell.Window.AnchorLeft : 0) | (below ? LayerShell.Window.AnchorBottom : LayerShell.Window.AnchorTop)
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    readonly property rect box: Qt.rect(list.x, list.y, list.width, list.height)
    onBoxChanged: Shell.setInput(win, [box])
    onVisibleChanged: Qt.callLater(() => Shell.setInput(win, [box]))
    Column {
        id: list
        x: 12; y: 12
        width: Config.notifWidth
        spacing: 10
        Repeater {
            model: win.notices
            delegate: NotificationCard { width: Config.notifWidth; source: win.notices; popup: true; radius: Theme.radius; color: Theme.panel; border { width: Theme.border; color: Theme.borderColor } }
        }
    }
}
