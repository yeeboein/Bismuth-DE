// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.taskmanager as TaskManager
import "../services"

Item {
    id: root
    required property int slot          // where it is in the dock
    required property var dock
    property var tasks                  // only for apps: KDE's task model...
    property var m                      // ...this app's row in it...
    property int row: -1                // ...and which row that is
    property bool isSpotlight: false
    property bool isTrash: false
    readonly property bool isTask: row >= 0
    readonly property var place: dock.places[slot] ?? { at: 0, size: dock.icon }

    // Indexes into the model go stale the moment it changes, so they are only ever made on the spot.
    function here() { return tasks.makeModelIndex(row); }
    function child(i) { return tasks.makeModelIndex(row, i); }
    readonly property string appId: String(m?.AppId ?? "").replace(/\.desktop$/, "")
    readonly property bool running: m?.IsWindow === true
    readonly property bool starting: m?.IsStartup === true
    readonly property bool active: m?.IsActive === true
    readonly property bool attention: m?.IsDemandingAttention === true
    readonly property int children: m?.ChildCount ?? 0
    readonly property string name: isSpotlight ? qsTr("Spotlight") : isTrash ? qsTr("Bin") : String(m?.AppName || m?.display || "")
    readonly property var badge: isTask && Config.dockBadges ? System.badges[appId] : undefined

    // ---- where -------------------------------------------------------------------------------------------------------
    readonly property real size: place.size
    readonly property real lift: dock.box ? dock.pad + (Config.dockIndicator === "none" ? 0 : 4) : 0
    readonly property real fromEdge: (dock.upright ? (dock.atLeft ? dock.box.x : dock.width - dock.box.x - dock.box.width) : dock.atTop ? dock.box.y : dock.height - dock.box.y - dock.box.height) + lift
    x: dock.upright ? dock.across(fromEdge, size) : place.at
    y: dock.upright ? place.at : dock.across(fromEdge, size)
    width: size
    height: size
    z: pointer.drag.active ? 5 : 0

    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.onPressAction: activate()

    Item {
        id: art
        width: parent.width
        height: parent.height
        // One bounce while an app starts.
        SequentialAnimation on y {
            running: root.starting && Look.animate
            loops: Animation.Infinite
            alwaysRunToEnd: true
            NumberAnimation { to: (root.dock.atTop ? 1 : -1) * root.dock.icon * 0.22; duration: Theme.duration * 1.4; easing.type: Easing.OutQuad }
            NumberAnimation { to: 0; duration: Theme.duration * 1.4; easing.type: Easing.InQuad }
        }
        Rectangle {
            visible: root.isSpotlight
            anchors { fill: parent; margins: root.size * 0.06 }
            radius: Math.min(width / 2, Theme.radius)
            color: Theme.accent
            Icon { anchors.centerIn: parent; size: parent.width * 0.56; source: "search"; mono: true; color: Theme.onAccent }
        }
        Icon {
            visible: !root.isSpotlight
            anchors.fill: parent
            source: root.isTrash ? (System.trashFull ? "user-trash-full" : "user-trash") : root.m?.decoration
            opacity: pointer.pressed && !pointer.drag.active ? 0.75 : 1
        }
        Rectangle {
            visible: (root.badge?.count ?? 0) > 0
            anchors { right: parent.right; top: parent.top; margins: -3 }
            height: Math.max(16, root.dock.icon * 0.36)
            width: Math.max(height, number.implicitWidth + 9)
            radius: height / 2
            color: Theme.bad
            Label { id: number; anchors.centerIn: parent; text: (root.badge?.count ?? 0) > 99 ? "99+" : root.badge?.count ?? ""; color: Theme.bg; scaleBy: 0.8; font.weight: Font.Bold }
        }
        Rectangle {
            visible: (root.badge?.progress ?? 0) > 0
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 3 }
            height: 5; radius: 2.5
            color: Theme.bg
            Rectangle { width: parent.width * Math.min(1, root.badge?.progress ?? 0); height: parent.height; radius: parent.radius; color: Theme.accent }
        }
    }

    // ---- open, active, wants you ---------------------------------------------------------------------------------------
    Row {
        visible: root.running && Config.dockIndicator !== "none"
        spacing: 3
        x: root.dock.upright ? (root.dock.atLeft ? -7 - width / 2 + 2 : parent.width + 4) : (parent.width - width) / 2
        y: root.dock.upright ? (parent.height - height) / 2 : root.dock.atTop ? -height - 3 : parent.height + 3
        rotation: root.dock.upright ? 90 : 0
        Repeater {
            model: Config.dockIndicator === "dot" ? Math.min(3, Math.max(1, root.children)) : 1
            Rectangle {
                width: Config.dockIndicator === "line" ? (root.active ? root.dock.icon * 0.5 : root.dock.icon * 0.2) : Config.dockIndicator === "glow" ? root.dock.icon * 0.7 : 4
                height: Config.dockIndicator === "line" ? 3 : 4
                radius: 2
                opacity: Config.dockIndicator === "glow" && !root.active ? 0.4 : 1
                color: root.attention ? Theme.warn : root.active ? Theme.accentText : Theme.soft
            }
        }
    }
    Rectangle {
        anchors { fill: parent; margins: -4 }
        visible: root.dock.keyboard && root.dock.current === root.slot
        color: "transparent"
        radius: Theme.radiusInner
        border { width: 2; color: Theme.accentText }
    }
    Panel {
        visible: Config.dockLabels && root.name !== "" && !root.dock.hidden && (pointer.containsMouse && !pointer.drag.active || root.dock.keyboard && root.dock.current === root.slot)
        color: Theme.bg
        radius: Theme.radiusInner
        width: tip.implicitWidth + 22
        height: 30
        x: root.dock.upright ? (root.dock.atLeft ? parent.width + 12 : -width - 12) : (parent.width - width) / 2
        y: root.dock.upright ? (parent.height - height) / 2 : root.dock.atTop ? parent.height + 8 : -height - 8
        Label { id: tip; anchors.centerIn: parent; text: root.name }
    }

    // ---- doing things --------------------------------------------------------------------------------------------------
    function activate() {
        if (isSpotlight) return dock.spotlight();
        if (isTrash) return Launcher.open("trash:/");
        if (children > 1) {
            // Several windows: go to the next one, or to the latest if none is in front.
            const kids = [];
            for (let i = 0; i < children; i++) kids.push(child(i));
            const now = kids.findIndex(k => tasks.data(k, TaskManager.AbstractTasksModel.IsActive));
            tasks.requestActivate(kids[(now + 1) % kids.length]);
        } else if (active) {
            tasks.requestToggleMinimized(here());
        } else {
            tasks.requestActivate(here());
        }
    }
    function pinId() { return String(m?.LauncherUrlWithoutIcon ?? "").replace(/^applications:/, "").replace(/^file:.*\//, ""); }
    function openMenu() {
        const at = root.mapToItem(null, width / 2, 0), s = dock.screen;
        const p = dock.upright ? Qt.point(dock.atLeft ? dock.width + 130 : s.width - dock.width - 130, at.y) : Qt.point(at.x, dock.atTop ? dock.thick + Config.dockGap + 12 : s.height - dock.thick - Config.dockGap - 12);
        const settings = { text: qsTr("Dock settings"), icon: "configure", run: () => Launcher.settings("Dock") };
        if (isSpotlight) return dock.menu.show(s, p, [settings, { text: qsTr("Remove from dock"), icon: "window-unpin", run: () => Config.set("dockSpotlight", false) }]);
        if (isTrash) return dock.menu.show(s, p, [{ text: qsTr("Open"), icon: "document-open", run: () => Launcher.open("trash:/") },
            { text: qsTr("Empty bin"), icon: "edit-delete", danger: true, enabled: System.trashFull, run: () => System.emptyTrash() }, { separator: true }, settings]);
        const T = TaskManager.AbstractTasksModel, id = pinId(), pinned = Config.dockPinned.includes(id), t = tasks.makePersistentModelIndex(row);
        const list = [];
        for (let i = 0; i < children; i++) {
            const k = tasks.makePersistentModelIndex(row, i);
            list.push({ text: tasks.data(k, Qt.DisplayRole), checked: tasks.data(k, T.IsActive), icon: "window", run: () => tasks.requestActivate(k) });
        }
        if (list.length) list.push({ separator: true });
        const actions = Launcher.info(appId).actions ?? [];
        for (const a of actions) list.push({ text: a.name, icon: a.icon, run: () => Launcher.action(appId, a.id) });
        if (actions.length) list.push({ separator: true });
        list.push(m.CanLaunchNewInstance && running ? { text: qsTr("New window"), icon: "window-new", run: () => tasks.requestNewInstance(t) } : !running && { text: qsTr("Open"), icon: "document-open", run: () => tasks.requestActivate(t) });
        list.push(id && { text: pinned ? qsTr("Unpin") : qsTr("Keep in dock"), icon: pinned ? "window-unpin" : "window-pin", run: () => Config.set("dockPinned", pinned ? Config.dockPinned.filter(p => p !== id) : [...Config.dockPinned, id]) });
        if (running) {
            const names = Services.desktops?.names ?? [], ids = Services.desktops?.ids ?? [];
            list.push({ separator: true });
            if (children < 2) {
                list.push({ text: qsTr("Keep above others"), icon: "window-keep-above", checked: m.IsKeepAbove, run: () => tasks.requestToggleKeepAbove(t) });
                list.push({ text: m.IsMaximized ? qsTr("Restore") : qsTr("Maximise"), icon: "window-maximize", run: () => tasks.requestToggleMaximized(t) });
            }
            ids.forEach((d, i) => { if (ids.length > 1 && !(m.VirtualDesktops ?? []).includes(d)) list.push({ text: qsTr("Move to %1").arg(names[i]), icon: "go-next", run: () => tasks.requestVirtualDesktops(t, [d]) }); });
            list.push({ text: children > 1 ? qsTr("Close all windows") : qsTr("Close"), icon: "window-close", danger: true, run: () => tasks.requestClose(t) });
        }
        list.push({ separator: true }, settings);
        dock.menu.show(s, p, list, name);
    }

    MouseArea {
        id: pointer
        anchors.fill: parent
        anchors.margins: -Config.dockSpacing / 2
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        property bool moved: false
        drag.target: root.isTask && pressedButtons === Qt.LeftButton ? ghost : null
        drag.threshold: 10
        onPressed: { moved = false; ghost.x = 0; ghost.y = 0; }
        onPositionChanged: {
            if (!drag.active) return;
            moved = true;
            // Pull an icon along the dock and the others make room.
            const p = mapToItem(null, mouseX, mouseY), at = root.dock.upright ? p.y : p.x;
            const to = Math.max(0, Math.min(root.tasks.count - 1, Math.floor((at - root.dock.restStart) / root.dock.step) - root.dock.lead));
            if (to !== root.row) root.tasks.move(root.row, to);
        }
        onReleased: if (moved) {
            root.tasks.syncLaunchers();
            Config.set("dockPinned", root.tasks.launcherList.map(l => l.replace(/^applications:/, "")));
        }
        onClicked: e => {
            if (moved) return;
            if (e.button === Qt.RightButton) root.openMenu();
            else if (e.button === Qt.MiddleButton && root.isTask) root.tasks.requestNewInstance(root.here());
            else root.activate();
        }
        onWheel: w => {
            if (root.children < 2) return;
            root.activate();
        }
    }
    Item { id: ghost; width: 1; height: 1 }
    DropArea {
        // Drop files on an app to open them with it, or on the bin.
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: e => {
            if (root.isTrash) System.trash(e.urls);
            else if (root.isTask) root.tasks.requestOpenUrls(root.here(), e.urls);
            e.accept(Qt.CopyAction);
        }
    }
}
