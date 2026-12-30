// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"
import "../pill"

// Notifications in a corner, for people who don't want them in the pill (or have turned the pill off).
Window {
    id: win
    readonly property string where: Config.notifPosition === "pill" && !Config.pillEnabled ? "topright" : Config.notifPosition
    readonly property var notices: Services.notifications?.popups ?? null
    color: "transparent"
    width: 412
    height: Math.max(1, list.height + 24)
    visible: Config.notifPopups && where !== "pill" && (Services.notifications?.waiting ?? 0) > 0
    LayerShell.Window.scope: "bismuth-notifications"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorRight | (where === "bottomright" ? LayerShell.Window.AnchorBottom : LayerShell.Window.AnchorTop)
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    Column {
        id: list
        x: 0; y: 12
        spacing: 10
        Repeater {
            model: win.where === "pill" ? null : win.notices
            delegate: NotificationCard { width: 400; source: win.notices; popup: true; radius: Theme.radius; color: Theme.panel; border { width: 1; color: Theme.line } }
        }
    }
}
