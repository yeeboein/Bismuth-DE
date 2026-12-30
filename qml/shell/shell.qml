// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import "services"
import "dock"
import "panel"
import "spotlight"
import "desktop"

// Everything the shell shows. Each part is a window of its own; "open" and "action" requests from the keyboard,
// Spotlight, bismuth-ctl and the other parts all end up here.
Parts {
    id: root

    readonly property var mainScreen: Application.screens[0]

    // In the KDE layout Plasma draws the desktop, the panel, notifications and volume popups.
    Instantiator {
        model: KdeLayout ? [] : Application.screens
        delegate: DesktopWindow { required property var modelData; screen: modelData; theMenu: theMenuWindow }
    }
    Instantiator {
        id: docks
        model: !(KdeLayout ? Config.kdeDock : Config.dockEnabled) ? [] : Config.dockScreens === "all" ? Application.screens : [root.mainScreen]
        delegate: Dock { id: one; required property var modelData; screen: modelData; menu: theMenuWindow; onSpotlight: spotlight.toggle(); onCentre: page => root.centre(one, page) }
    }
    Spotlight { id: spotlight; screen: root.mainScreen }
    Menu { id: theMenuWindow }
    property var centreWindow: KdeLayout ? null : centreComponent.createObject(root)
    property Component centreComponent: Component { Centre { screen: root.mainScreen; menu: theMenuWindow } }
    Instantiator { model: KdeLayout ? 0 : 1; delegate: Popups { screen: root.mainScreen } }
    Instantiator { model: KdeLayout ? 0 : 1; delegate: Osd { screen: root.mainScreen } }
    function centre(dock, page) { spotlight.hide(); centreWindow?.toggle(dock ?? (docks.count ? docks.objectAt(0) : null), page); }
    function say(icon, text) { KdeLayout ? Shell.plasmaSays(icon, text) : System.osd("text", icon, -1, text); }

    Component.onCompleted: { Theme.glass = Shell.canBlur() && Config.blur; Services.notifications; if (!KdeLayout) Tray.items; Projects.current; }

    function open(what) {
        switch (what) {
        case "spotlight": case "": spotlight.toggle(); break;
        case "projects": spotlight.show("proj "); break;
        case "clipboard": spotlight.show("clip "); break;
        case "emoji": spotlight.show(":"); break;
        case "saveproject": spotlight.saveProject(); break;
        case "control": root.centre(null, ""); break;
        case "calendar": root.centre(null, "calendar"); break;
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
        case "layout": root.useLayout(arg === "dock" || arg === "kde" ? arg : KdeLayout ? "dock" : "kde"); break;
        case "widgets": open("widgets"); break;
        case "timer": Services.addTimer(Number(arg) || 5, rest.join(" ")); break;
        case "dock": if (docks.count) docks.objectAt(0).openNumber(Number(arg)); break;
        default: Shell.log("Unknown action: " + what);
        }
    }
    function useLayout(which) { Config.setMany(Look.layoutSettings(which), which === "kde" ? qsTr("KDE layout") : qsTr("Dock layout")); }
    Connections { target: Shell; function onOpenRequested(what) { root.open(what); } function onActionRequested(what) { root.act(what); } }
    Connections { target: Finder; function onShellAction(name) { root.act(name); } function onNoted() { System.notesChanged(); } }
    Connections { target: Config; function onChanged() { Theme.glass = Shell.canBlur() && Config.blur; } }
    Connections { target: KdeLayout ? System : null; function onOsd(kind, icon, percent, text) { if (percent < 0) Shell.plasmaSays(icon, text); } }
    Connections { target: Projects; function onMessage(text) { root.say("folder-development", text); } }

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
