// SPDX-License-Identifier: GPL-3.0-or-later
// Three-finger touchpad swipes. From Devium Gestures (GPL-3.0).
import QtQuick
import org.kde.kwin

Item {
    id: root

    DBusCall {
        id: shortcut
        service: "org.kde.kglobalaccel"
        path: "/component/kwin"
        dbusInterface: "org.kde.kglobalaccel.Component"
        method: "invokeShortcut"
    }
    function invoke(name) { shortcut.arguments = [name]; shortcut.call(); }

    function inUse(desktop) {
        return Workspace.windows.some(w => w.normalWindow && !w.skipTaskbar && !w.onAllDesktops && w.desktops.includes(desktop));
    }
    function step(by) {
        const all = Workspace.desktops, i = all.indexOf(Workspace.currentDesktop);
        if (i < 0 || i + by < 0) return;
        if (i + by >= all.length) {
            // Past the last one there is a new, empty workspace, unless this one is empty already.
            if (!inUse(all[i]) || all.length >= 12) return;
            Workspace.createDesktop(all.length, "");
        }
        Workspace.currentDesktop = Workspace.desktops[i + by];
    }

    component Swipe: SwipeGestureHandler {
        fingerCount: 3
        deviceType: SwipeGestureHandler.Device.Touchpad
    }
    Swipe { direction: SwipeGestureHandler.Direction.Up; onActivated: root.invoke("Overview") }
    Swipe { direction: SwipeGestureHandler.Direction.Down; onActivated: root.invoke("Show Desktop") }
    Swipe { direction: SwipeGestureHandler.Direction.Left; onActivated: root.step(1) }
    Swipe { direction: SwipeGestureHandler.Direction.Right; onActivated: root.step(-1) }
}
