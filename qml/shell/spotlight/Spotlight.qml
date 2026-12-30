// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.layershell as LayerShell
import "../services"

// One key for everything. What it finds comes from Finder (ported from Devium Spotlight) and, below that, KRunner.
Window {
    id: win
    property bool saving: false       // asking what to call this workspace
    readonly property int rowHeight: 54
    readonly property bool emojis: list.model.length > 0 && list.model[0].tag === qsTr("Emoji") && list.model[0].kind === "copy"
    readonly property bool grid: !saving && field.text === "" && Config.spotGrid
    property string said: ""

    color: "transparent"
    visible: false
    width: screen.width
    height: screen.height
    LayerShell.Window.scope: "bismuth-spotlight"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityExclusive

    function toggle() { visible ? hide() : show(""); }
    function show(text) {
        saving = false; said = "";
        field.text = text;
        Finder.query = text;
        apps.model = Finder.allApps();
        apps.currentIndex = 0;
        visible = true;
        field.forceActiveFocus();
        requestActivate();
        appear.restart();
    }
    function hide() { visible = false; Finder.query = ""; field.text = ""; saving = false; }
    function saveProject() { show(""); saving = true; field.text = Projects.current ? Projects.get(Projects.current).name ?? "" : ""; field.selectAll(); }
    function choose(r) {
        if (!r || r.kind === "none") return;
        if (r.kind === "krunner") { more.item.run(r.value); hide(); return; }
        said = Finder.activate(r);
        said ? closing.restart() : hide();
    }
    Timer { id: closing; interval: 550; onTriggered: win.hide() }

    readonly property var results: {
        const own = Finder.results;
        if (!Config.spotKRunner || !more.item || !field.text || /^[>:]/.test(field.text)) return own;
        const seen = new Set(own.map(r => r.title.toLowerCase()));
        const web = r => r.kind === "open" && r.tag === qsTr("Web"), sum = own.some(r => r.tag === qsTr("Answer"));
        const extra = more.item.results.filter(r => !seen.has(r.title.toLowerCase()) && !(sum && /calc|unit/i.test(r.tag)));
        return [...own.filter(r => !web(r)), ...extra, ...own.filter(web)];
    }

    MouseArea { anchors.fill: parent; onPressed: win.hide() }
    // KDE's search brings a lot of plugins, so it is loaded by the first letter and let go a minute after closing.
    property bool searching: false
    Timer { interval: 60000; running: !win.visible && win.searching; onTriggered: win.searching = false }
    Connections { target: field; function onTextChanged() { if (field.text) win.searching = true; } }
    Loader { id: more; active: Config.spotKRunner && win.searching; source: "KRunner.qml"; onLoaded: item.query = Qt.binding(() => /^[>:]/.test(field.text) || win.saving ? "" : field.text) }

    Panel {
        id: panel
        width: Math.min(Config.spotWidth, win.width - 40)
        height: Math.min(content.height + 20, win.height - y - 20)
        x: Math.round((win.width - width) / 2)
        y: Math.round(Config.spotPosition === "top" ? (Config.dockEnabled && Config.dockPosition === "top" ? Config.dockSize + 2 * Config.dockPadding + Config.dockGap : 0) + 24 : Config.spotPosition === "middle" ? win.height * 0.28 : win.height * 0.16)
        clip: true
        transformOrigin: Item.Top
        Behavior on height { enabled: win.visible; NumberAnimation { duration: Theme.duration * 0.7; easing.type: Theme.easing } }
        onHeightChanged: blur()
        onVisibleChanged: Qt.callLater(blur)
        function blur() { Shell.setBlur(win, Qt.rect(x, y, width, height), radius, Config.blur && Config.panelOpacity < 100); }
        MouseArea { anchors.fill: parent }
        ParallelAnimation {
            id: appear
            NumberAnimation { target: panel; property: "opacity"; from: Theme.duration ? 0 : 1; to: 1; duration: Theme.duration * 0.7 }
            NumberAnimation { target: panel; property: "scale"; from: Theme.duration ? 0.97 : 1; to: 1; duration: Theme.duration; easing.type: Theme.easing }
        }

        Column {
            id: content
            x: 10; y: 10
            width: parent.width - 20
            spacing: 8

            Item {
                width: parent.width; height: 48
                Icon { id: glass; x: 10; anchors.verticalCenter: parent.verticalCenter; source: win.saving ? "document-save" : "search"; mono: true; color: Theme.soft; size: 24 }
                TextInput {
                    id: field
                    anchors { left: glass.right; leftMargin: 14; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                    color: Theme.text
                    font { family: Theme.font; pointSize: Theme.size * 1.75 }
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.onAccent
                    selectByMouse: true
                    clip: true
                    Accessible.name: qsTr("Search")
                    onTextChanged: if (!win.saving && win.visible) { win.said = ""; wait.restart(); }
                    Timer { id: wait; interval: 45; onTriggered: { Finder.query = field.text; list.currentIndex = 0; } }
                    Label {
                        anchors.fill: parent
                        visible: field.text === ""
                        text: win.saving ? qsTr("Name this project") : qsTr("Search apps, files, 2+2, :emoji, > command")
                        soft: true; opacity: 0.8
                        font.pointSize: field.font.pointSize
                    }
                    Keys.onPressed: e => {
                        const ctrl = e.modifiers & Qt.ControlModifier, alt = e.modifiers & Qt.AltModifier;
                        const view = win.grid ? apps : list, across = win.grid ? apps.across : win.emojis ? 8 : 1, n = view.count;
                        const move = by => { if (n) view.currentIndex = across > 1 ? Math.max(0, Math.min(n - 1, view.currentIndex + by)) : (view.currentIndex + by + n) % n; };
                        e.accepted = true;
                        if (e.key === Qt.Key_Escape) field.text && !win.saving ? field.text = "" : win.hide();
                        else if (win.saving && (e.key === Qt.Key_Return || e.key === Qt.Key_Enter)) { if (field.text.trim()) { Projects.save(field.text.trim()); win.hide(); } }
                        else if (win.saving) e.accepted = false;
                        else if (alt && e.key >= Qt.Key_1 && e.key <= Qt.Key_9) win.choose(view.model[e.key - Qt.Key_1]);
                        else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) { if (wait.running) { wait.stop(); Finder.query = field.text; list.currentIndex = 0; } win.choose(view.model[view.currentIndex]); }
                        else if (e.key === Qt.Key_Down || ctrl && (e.key === Qt.Key_N || e.key === Qt.Key_J)) move(across);
                        else if (e.key === Qt.Key_Up || ctrl && (e.key === Qt.Key_P || e.key === Qt.Key_K)) move(-across);
                        else if (e.key === Qt.Key_PageDown) move(across * 4);
                        else if (e.key === Qt.Key_PageUp) move(-across * 4);
                        else if (across > 1 && e.key === Qt.Key_Right && (win.grid || cursorPosition === length)) move(1);
                        else if (across > 1 && e.key === Qt.Key_Left && win.grid) move(-1);
                        else if (e.key === Qt.Key_Tab) move(1);
                        else if (e.key === Qt.Key_Backtab) move(-1);
                        else e.accepted = false;
                    }
                }
            }

            // Nothing typed: projects, then every app, the ones you use most first.
            Flow {
                visible: win.grid && Config.spotProjects && chips.count > 0
                width: parent.width
                spacing: 8
                leftPadding: 6
                Repeater {
                    id: chips
                    model: win.visible ? Projects.list().slice(0, 5) : []
                    Button {
                        required property var modelData
                        icon: "folder-development"
                        text: modelData.name
                        primary: modelData.open
                        activeFocusOnTab: false
                        onClicked: { Projects.open(modelData.id); win.hide(); }
                    }
                }
            }
            GridView {
                id: apps
                visible: win.grid
                readonly property int across: Math.max(4, Math.floor(width / 108))
                width: parent.width
                height: visible ? Math.min(Math.ceil(count / across), 4) * cellHeight : 0
                cellWidth: width / across
                cellHeight: 98
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                delegate: Rectangle {
                    id: cell
                    required property var modelData
                    required property int index
                    width: apps.cellWidth; height: apps.cellHeight
                    radius: Theme.inner(10)
                    color: apps.currentIndex === index ? Theme.hover : "transparent"
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.title
                    Icon { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 12 } source: cell.modelData.icon; size: 44 }
                    Label { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 } horizontalAlignment: Text.AlignHCenter; text: cell.modelData.title; scaleBy: 0.92 }
                    HoverHandler { onPointChanged: apps.currentIndex = cell.index }
                    TapHandler { onTapped: win.choose(cell.modelData) }
                }
            }

            GridView {   // emoji look better side by side
                visible: win.emojis
                width: parent.width
                height: visible ? Math.ceil(count / 8) * cellHeight : 0
                cellWidth: width / 8; cellHeight: 62
                interactive: false
                model: win.emojis ? win.results : []
                delegate: Rectangle {
                    id: face
                    required property var modelData
                    required property int index
                    width: GridView.view.cellWidth; height: 62
                    radius: Theme.inner(10)
                    color: list.currentIndex === index ? Theme.hover : "transparent"
                    Accessible.name: modelData.title
                    Icon { anchors.centerIn: parent; source: face.modelData.icon; size: 36 }
                    HoverHandler { onPointChanged: list.currentIndex = face.index }
                    TapHandler { onTapped: win.choose(face.modelData) }
                }
            }
            ListView {
                id: list
                visible: !win.grid && !win.saving && count > 0 && !win.emojis
                width: parent.width
                height: visible ? Math.min(count, Config.spotMax) * win.rowHeight : 0
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: win.grid ? [] : win.results
                highlightMoveDuration: Theme.duration / 2
                delegate: Rectangle {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property bool on: ListView.isCurrentItem
                    readonly property color ink: on ? Theme.onAccent : Theme.text
                    width: list.width; height: win.rowHeight
                    radius: Theme.inner(10)
                    color: on ? Theme.accent : hover.hovered ? Theme.raised : "transparent"
                    Accessible.role: Accessible.ListItem
                    Accessible.name: modelData.title + ", " + modelData.tag
                    Icon { id: pic; x: 11; anchors.verticalCenter: parent.verticalCenter; source: row.modelData.icon; size: 32 }
                    Column {
                        anchors { left: pic.right; leftMargin: 13; right: tag.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        Label { width: parent.width; text: row.modelData.title; color: row.ink; scaleBy: 1.06; maximumLineCount: 1 }
                        Label { width: parent.width; visible: text !== ""; text: row.modelData.sub ?? ""; color: row.on ? row.ink : Theme.soft; opacity: row.on ? 0.78 : 1; scaleBy: 0.88; maximumLineCount: 1 }
                    }
                    Rectangle {
                        id: tag
                        anchors { right: parent.right; rightMargin: 11; verticalCenter: parent.verticalCenter }
                        width: words.implicitWidth + 18; height: 22
                        radius: Math.min(11, Theme.inner(16) + 5)
                        color: Qt.alpha(row.ink, 0.12)
                        Label { id: words; anchors.centerIn: parent; text: row.modelData.tag; color: row.ink; opacity: 0.85; scaleBy: 0.84 }
                    }
                    HoverHandler { id: hover }
                    TapHandler { onTapped: win.choose(row.modelData) }
                }
            }
            Label {
                width: parent.width - 16
                horizontalAlignment: Text.AlignRight
                readonly property string verb: ({ copy: qsTr("copy"), terminal: qsTr("run in the terminal"), run: qsTr("run"), note: qsTr("save") })[list.model[list.currentIndex]?.kind] ?? qsTr("open")
                text: win.said || (win.saving ? qsTr("Enter to save, Esc to close") : win.emojis ? list.model[list.currentIndex]?.title ?? ""
                    : list.count || win.grid ? qsTr("Enter to %1   ·   arrows to choose   ·   Alt+1 to 9 to jump").arg(verb) : field.text ? qsTr("Nothing found") : "")
                color: win.said ? Theme.good : Theme.soft
                scaleBy: 0.85
            }
        }
    }
}
