// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "services"
import "dock"
import "pill"
import "spotlight"
import "desktop"

// Everything the shell shows. Each part is a window of its own; "open" and "action" requests from the keyboard,
// Spotlight, bismuth-ctl and the other parts all end up here.
Parts {
    id: root

    readonly property var mainScreen: Application.screens[0]

    Instantiator {
        model: Application.screens
        delegate: DesktopWindow { required property var modelData; screen: modelData; theMenu: theMenuWindow }
    }
    Instantiator {
        id: docks
        model: !Config.dockEnabled ? [] : Config.dockScreens === "all" ? Application.screens : [root.mainScreen]
        delegate: Dock { required property var modelData; screen: modelData; menu: theMenuWindow; onSpotlight: spotlight.toggle() }
    }
    Instantiator {
        id: pills
        model: !Config.pillEnabled ? [] : Config.pillScreens === "all" ? Application.screens : [root.mainScreen]
        delegate: Pill { required property var modelData; screen: modelData; main: modelData === root.mainScreen; menu: theMenuWindow }
    }
    Spotlight { id: spotlight; screen: root.mainScreen }
    Popups { screen: root.mainScreen }
    Menu { id: theMenuWindow }

    Component.onCompleted: { Theme.glass = Shell.canBlur() && Config.blur; Services.notifications; Tray.items; Projects.current; }

    function open(what) {
        switch (what) {
        case "spotlight": case "": spotlight.toggle(); break;
        case "projects": spotlight.show("proj "); break;
        case "clipboard": spotlight.show("clip "); break;
        case "emoji": spotlight.show(":"); break;
        case "saveproject": spotlight.saveProject(); break;
        case "control": spotlight.hide(); if (pills.count) pills.objectAt(0).toggle(); break;
        case "dock": if (docks.count) docks.objectAt(0).takeKeyboard(); break;
        case "settings": Launcher.settings(); break;
        case "widgets": Config.set("widgets", true); Services.editWidgets = !Services.editWidgets; break;
        default: spotlight.show(what);
        }
    }
    function act(what) {
        const [name, arg, ...rest] = what.split(" ");
        const on = arg === "on";
        switch (name) {
        case "scheme": Config.set("scheme", arg); break;
        case "wifi": Services.network?.setEnabled(on); break;
        case "bluetooth": Services.bluetooth?.setEnabled(on); break;
        case "mute": Services.audio?.setMuted(on); break;
        case "focus": Services.notifications?.setFocus(arg === "toggle" ? !Services.notifications.focus : on); break;
        case "tiling": System.toggleTiling(); break;
        case "lock": System.lock(); break;
        case "logout": case "shutdown": case "reboot": case "suspend": System.leave(name); break;
        case "undo": Config.undo(); break;
        case "widgets": open("widgets"); break;
        case "timer": Services.addTimer(Number(arg) || 5, rest.join(" ")); break;
        case "dock": if (docks.count) docks.objectAt(0).openNumber(Number(arg)); break;
        default: Shell.log("Unknown action: " + what);
        }
    }
    Connections { target: Shell; function onOpenRequested(what) { root.open(what); } function onActionRequested(what) { root.act(what); } }
    Connections { target: Finder; function onShellAction(name) { root.act(name); } function onNoted() { System.notesChanged(); } }
    Connections { target: Config; function onChanged() { Theme.glass = Shell.canBlur() && Config.blur; } }
    Connections { target: Projects; function onMessage(text) { System.osd("text", "folder-development", -1, text); } }

    // Animations that can't keep up are worse than none. Watched only while something moves.
    FrameAnimation {
        property int frames: 0
        property real total: 0
        running: Config.animations === "auto" && Look.animate && Services.moving > 0
        onRunningChanged: { frames = 0; total = 0; }
        onTriggered: {
            if (++frames <= 3) return;
            total += frameTime;
            if (frames === 40) {
                if (total / 37 > 0.045) Look.reportSlowFrames(total / 37 * 1000);
                frames = 0; total = 0;
            }
        }
    }
}
