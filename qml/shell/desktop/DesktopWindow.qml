// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"

// The wallpaper, and widgets or files if you want them.
Window {
    id: win
    property Menu theMenu
    visible: true
    color: Theme.bg
    width: screen.width
    height: screen.height
    readonly property bool main: screen === Application.screens[0]
    readonly property bool editing: Services.editWidgets && main
    LayerShell.Window.scope: "desktop"
    LayerShell.Window.layer: LayerShell.Window.LayerBackground
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: editing || Config.desktopIcons ? LayerShell.Window.KeyboardInteractivityOnDemand : LayerShell.Window.KeyboardInteractivityNone

    Image {
        id: old
        anchors.fill: parent
        fillMode: now.fillMode
        sourceSize: now.sourceSize
    }
    Image {
        id: now
        anchors.fill: parent
        source: "file://" + Look.wallpaper.split("/").map(encodeURIComponent).join("/")
        sourceSize: Config.wallpaperFill === "crop" ? Qt.size(win.width * Screen.devicePixelRatio, 0) : undefined
        asynchronous: true
        cache: false
        fillMode: ({ crop: Image.PreserveAspectCrop, fit: Image.PreserveAspectFit, tile: Image.Tile, center: Image.Pad })[Config.wallpaperFill]
        onStatusChanged: if (status === Image.Ready) { fade.restart(); }
        NumberAnimation on opacity { id: fade; from: Theme.duration ? 0 : 1; to: 1; duration: Theme.duration * 2; onFinished: old.source = now.source }
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: p => theMenu.show(win.screen, Qt.point(p.position.x + 130, p.position.y), [
            { text: win.editing ? qsTr("Done arranging") : qsTr("Arrange widgets"), icon: "edit", run: () => Shell.open("widgets") },
            Config.widgets && { text: qsTr("Hide widgets"), icon: "view-hidden", run: () => { Services.editWidgets = false; Config.set("widgets", false); } },
            { text: qsTr("Show files here"), icon: "folder", checked: Config.desktopIcons, run: () => Config.set("desktopIcons", !Config.desktopIcons) },
            { separator: true },
            { text: qsTr("Save workspace as a project"), icon: "document-save", run: () => Shell.open("saveproject") },
            { text: qsTr("Open a terminal"), icon: "utilities-terminal", run: () => Launcher.terminal("") },
            { text: qsTr("Change the wallpaper"), icon: "preferences-desktop-wallpaper", run: () => Launcher.settings("Wallpaper") },
            { text: qsTr("Settings"), icon: "configure", run: () => Launcher.settings() }])
    }
    Loader { anchors.fill: parent; active: Config.desktopIcons && win.main; source: "Files.qml" }
    Loader { anchors.fill: parent; active: Config.widgets && win.main; sourceComponent: Widgets { editing: win.editing } }
}
