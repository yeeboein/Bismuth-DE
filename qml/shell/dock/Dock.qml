// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import org.kde.taskmanager as TaskManager
import "../services"
import "../desktop"

// Floating, centred, and out of the way when a window needs the room.
// Icons near the pointer grow. Their places are worked out from where the pointer is over the dock at rest, so an
// icon never slides out from under it.
Window {
    id: win
    property Menu menu
    signal spotlight

    readonly property bool upright: Config.dockPosition !== "bottom"
    readonly property bool atLeft: Config.dockPosition === "left"
    readonly property int icon: Config.dockSize
    readonly property int step: icon + Config.dockSpacing
    readonly property int pad: Math.max(6, Math.round(icon * 0.16))
    readonly property int thick: icon + pad * 2 + (Config.dockIndicator === "none" ? 0 : 4)
    readonly property real most: icon * (1 + Config.dockZoom / 100)
    readonly property int room: Math.ceil(Config.dockGap + thick + (most - icon) + 46)   // grown icons and the name above them

    color: "transparent"
    visible: true
    width: upright ? room : screen.width
    height: upright ? screen.height : room
    LayerShell.Window.scope: "dock"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: upright ? (atLeft ? LayerShell.Window.AnchorLeft : LayerShell.Window.AnchorRight) : LayerShell.Window.AnchorBottom
    LayerShell.Window.exclusionZone: Config.dockHide === "never" ? thick + Config.dockGap : -1
    LayerShell.Window.keyboardInteractivity: keyboard ? LayerShell.Window.KeyboardInteractivityExclusive : LayerShell.Window.KeyboardInteractivityNone

    // ---- what is in it ----------------------------------------------------------------------------------------------
    TaskManager.VirtualDesktopInfo { id: desktops }
    TaskManager.ActivityInfo { id: activities }
    TaskManager.TasksModel {
        id: taskModel
        // Set after everything else: the model sorts by name whenever its sorting changes, and would lose your order.
        Component.onCompleted: pin()
        function pin() { launcherList = Config.dockPinned.map(d => "applications:" + d); }
        groupMode: TaskManager.TasksModel.GroupApplications
        groupInline: false
        groupingWindowTasksThreshold: -1
        sortMode: TaskManager.TasksModel.SortManual
        launchInPlace: true
        separateLaunchers: false
        filterByVirtualDesktop: !Config.dockAllWorkspaces
        virtualDesktop: desktops.currentDesktop
        filterByActivity: true
        activity: activities.currentActivity
        filterByScreen: Config.dockScreens === "all"
        screenGeometry: Qt.rect(win.screen.virtualX, win.screen.virtualY, win.screen.width, win.screen.height)
    }
    Connections { target: Config; function onChanged(keys) { if (keys.includes("dockPinned")) taskModel.pin(); } }
    readonly property int lead: Config.dockSpotlight ? 1 : 0
    readonly property int tail: Config.dockTrash ? 1 : 0
    readonly property int count: lead + taskModel.count + tail

    // ---- geometry along the dock -------------------------------------------------------------------------------------
    readonly property real middle: (upright ? height : width) / 2
    readonly property real restLength: count * step - Config.dockSpacing + (tail ? 12 : 0)
    readonly property real restStart: middle - restLength / 2
    property real pointer: middle       // along the dock
    property real grown: 0              // 0 at rest, 1 with the pointer on it
    readonly property bool grow: hover.hovered && !hidden && Config.dockZoom > 0 && Look.animate
    onGrowChanged: { growAnimation.to = grow ? 1 : 0; growAnimation.restart(); }
    NumberAnimation { id: growAnimation; target: win; property: "grown"; duration: Theme.duration; easing.type: Theme.easing; onRunningChanged: Services.moving += running ? 1 : -1 }

    function restAt(i) { return restStart + i * step + (tail && i === count - 1 ? 12 : 0); }
    function scaleAt(i) {
        if (grown === 0) return 1;
        const d = (restAt(i) + icon / 2 - pointer) / (step * Config.dockSpread * 0.62);
        return 1 + grown * Config.dockZoom / 100 * Math.exp(-d * d);
    }
    // [{ at, size }] for every item, with the point under the pointer staying where it is
    readonly property var places: {
        const out = [];
        let before = 0, extra = 0;
        for (let i = 0; i < count; i++) {
            const more = icon * (scaleAt(i) - 1), rest = restAt(i);
            out.push({ at: rest + extra, size: icon + more });
            before += pointer > rest + icon ? more : pointer > rest ? more * (pointer - rest) / icon : 0;
            extra += more;
        }
        for (const p of out) p.at -= before;
        return out;
    }
    readonly property real start: count ? places[0].at - pad : middle
    readonly property real end: count ? places[count - 1].at + places[count - 1].size + pad : middle

    // ---- getting out of the way ---------------------------------------------------------------------------------------
    readonly property rect home: upright
        ? Qt.rect(screen.virtualX + (atLeft ? 0 : screen.width - thick - Config.dockGap), screen.virtualY + restStart - pad, thick + Config.dockGap, restLength + pad * 2)
        : Qt.rect(screen.virtualX + restStart - pad, screen.virtualY + screen.height - thick - Config.dockGap, restLength + pad * 2, thick + Config.dockGap)
    property bool covered: false
    Instantiator {
        id: windows
        active: Config.dockHide === "dodge"
        model: TaskManager.TasksModel {
            groupMode: TaskManager.TasksModel.GroupDisabled
            filterByVirtualDesktop: true
            virtualDesktop: desktops.currentDesktop
            filterByActivity: true
            activity: activities.currentActivity
            filterMinimized: true
        }
        delegate: QtObject {
            required property var model
            readonly property rect area: model.IsWindow ? model.Geometry : Qt.rect(0, 0, 0, 0)
            onAreaChanged: win.look()
        }
        onObjectAdded: Qt.callLater(win.look)
        onObjectRemoved: Qt.callLater(win.look)
        onActiveChanged: Qt.callLater(win.look)
    }
    onHomeChanged: Qt.callLater(look)
    function look() {
        const h = home;
        let hit = false;
        for (let i = 0; i < windows.count && !hit; i++) {
            const a = windows.objectAt(i)?.area;
            hit = !!a && a.width > 0 && a.x < h.x + h.width && a.x + a.width > h.x && a.y < h.y + h.height && a.y + a.height > h.y;
        }
        covered = hit;
    }
    property bool wanted: false     // the pointer asked for it at the edge
    readonly property bool hidden: !wanted && !keyboard && (Config.dockHide === "auto" || (Config.dockHide === "dodge" && covered))
    property real away: hidden ? 1 : 0
    Behavior on away { NumberAnimation { duration: Theme.duration; easing.type: Theme.easing } }
    Timer { id: leave; interval: 350; onTriggered: if (!hover.hovered && !win.menu.visible) win.wanted = false; else restart() }

    // ---- which parts of the window catch the pointer --------------------------------------------------------------------
    function across(v, size) { return upright ? (atLeft ? v : width - v - size) : height - v - size; }   // distance from the edge
    readonly property rect box: {
        const from = Config.dockGap * (1 - away) - (thick + 4) * away;
        return upright ? Qt.rect(across(from, thick), start, thick, end - start) : Qt.rect(start, across(from, thick), end - start, thick);
    }
    readonly property rect edge: upright ? Qt.rect(across(0, 2), home.y - screen.virtualY, 2, home.height) : Qt.rect(home.x - screen.virtualX, height - 2, home.width, 2)
    readonly property rect reach: hidden ? edge
        : upright ? Qt.rect(atLeft ? 0 : width - thick - Config.dockGap, box.y, thick + Config.dockGap, box.height)
                  : Qt.rect(box.x, height - thick - Config.dockGap, box.width, thick + Config.dockGap)
    onReachChanged: Shell.setInput(win, [reach])
    onBoxChanged: Shell.setBlur(win, box, plate.radius, Config.blur && !hidden && Config.panelOpacity < 100)
    onVisibleChanged: Qt.callLater(() => { Shell.setInput(win, [reach]); Shell.setBlur(win, box, plate.radius, Config.blur); })

    // ---- keyboard: Super+B, arrows, Enter; Super+1 to 9 ----------------------------------------------------------------
    property bool keyboard: false
    property int current: 0
    function takeKeyboard() { keyboard = true; current = lead; keys.forceActiveFocus(); requestActivate(); }
    function openNumber(n) { const i = lead + n - 1; if (i < lead + taskModel.count) itemAt(i).activate(); }
    function itemAt(i) { return i < lead ? search : i < lead + taskModel.count ? items.itemAt(i - lead) : bin; }
    Item {
        id: keys
        focus: true
        Keys.onPressed: e => {
            const back = win.upright ? Qt.Key_Up : Qt.Key_Left, forward = win.upright ? Qt.Key_Down : Qt.Key_Right;
            const item = win.itemAt(win.current);
            if (e.key === back || e.key === Qt.Key_Backtab) win.current = (win.current + win.count - 1) % win.count;
            else if (e.key === forward || e.key === Qt.Key_Tab) win.current = (win.current + 1) % win.count;
            else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) { win.keyboard = false; item.activate(); }
            else if (e.key === Qt.Key_Menu || (e.key === Qt.Key_F10 && e.modifiers & Qt.ShiftModifier)) { win.keyboard = false; item.openMenu(); }
            else if (e.key === Qt.Key_Escape) win.keyboard = false;
            else return;
            e.accepted = true;
        }
    }

    // ---- drawing ------------------------------------------------------------------------------------------------------
    Item {
        anchors.fill: parent
        HoverHandler {
            id: hover
            onPointChanged: {
                if (win.hidden) { win.wanted = true; return; }
                win.pointer = win.upright ? point.position.y : point.position.x;
            }
            onHoveredChanged: hovered ? leave.stop() : leave.restart()
        }
        Panel { id: plate; x: win.box.x; y: win.box.y; width: win.box.width; height: win.box.height }
        Rectangle {
            visible: win.tail > 0 && win.count > 1
            readonly property real at: win.count > 1 ? win.places[win.count - 1].at - 6 - Config.dockSpacing / 2 : 0
            x: win.upright ? plate.x + (plate.width - width) / 2 : at
            y: win.upright ? at : plate.y + (plate.height - height) / 2
            width: win.upright ? win.icon * 0.6 : 1
            height: win.upright ? 1 : win.icon * 0.6
            color: Theme.line
        }
        DockItem { id: search; visible: win.lead > 0; slot: 0; dock: win; isSpotlight: true }
        Repeater {
            id: items
            model: taskModel
            delegate: DockItem {
                required property var model
                required property int index
                slot: index + win.lead; dock: win; tasks: taskModel; m: model; row: index
            }
        }
        DockItem { id: bin; visible: win.tail > 0; slot: win.count - 1; dock: win; isTrash: true }
    }
}
