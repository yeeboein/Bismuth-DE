// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.taskmanager as TaskManager

QtObject {
    readonly property TaskManager.VirtualDesktopInfo info: TaskManager.VirtualDesktopInfo { }
    readonly property var current: info.currentDesktop
    readonly property var ids: info.desktopIds
    readonly property var names: info.desktopNames
    readonly property string name: names[ids.indexOf(current)] ?? ""
}
