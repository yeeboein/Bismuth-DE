// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// One settings app. The pages are built from data/schema.json, so a setting added there shows up here, in search
// and in bismuth-ctl. Every change can be undone.
Window {
    id: win
    width: 1080
    height: 760
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: qsTr("Settings")
    color: Theme.bg

    readonly property var schema: Config.schema()
    readonly property var icons: ({ "Look": "draw-brush", "Motion": "media-playback-start", "Wallpaper": "viewimage", "Dock": "view-list-icons", "Pill": "clock", "Spotlight": "search",
        "Control centre": "configure", "Notifications": "notifications", "Desktop": "user-desktop", "Windows": "window", "Lock and login": "system-lock-screen", "Projects": "code-context", "Privacy": "view-hidden" })
    readonly property var pages: {
        const out = [];
        for (const s of schema) if (!s.hidden && !out.includes(s.page)) out.push(s.page);
        return out;
    }
    property string page: "Look"
    property string target: ""        // a setting to jump to
    readonly property bool searching: search.text.trim() !== ""

    function go(to) {
        if (!to) return;
        search.text = "";
        const s = schema.find(s => s.key === to);
        page = s ? s.page : pages.find(p => p.toLowerCase() === to.toLowerCase()) ?? (["KDE", "History"].includes(to) ? to : page);
        target = s ? to : "";
    }
    Component.onCompleted: { go(startPage); search.input.forceActiveFocus(); }
    Connections { target: Pages; function onAsked(page) { win.go(page); win.raise(); win.requestActivate(); } }
    Shortcut { sequences: [StandardKey.Undo]; onActivated: Config.undo() }
    Shortcut { sequences: [StandardKey.Redo]; onActivated: Config.redo() }
    Shortcut { sequences: [StandardKey.Find]; onActivated: search.input.forceActiveFocus() }
    Shortcut { sequences: [StandardKey.Quit, StandardKey.Close]; onActivated: Qt.quit() }

    property int version: 0           // goes up with every change to the history
    Connections { target: Config; function onHistoryChanged() { win.version++; } }
    readonly property var history: version >= 0 ? Config.history() : []

    // ---- left: search and pages ---------------------------------------------------------------------------------------
    Rectangle { width: side.width + 32; height: parent.height; color: Theme.surface }
    Column {
        id: side
        x: 16; y: 16
        width: 216
        spacing: 14
        Field { id: search; width: parent.width; icon: "search"; placeholder: qsTr("Search settings"); input.Keys.onDownPressed: menu.forceActiveFocus(); input.Keys.onEscapePressed: text = "" }
        ListView {
            id: menu
            width: parent.width
            height: win.height - y - 32
            clip: true
            activeFocusOnTab: true
            model: [...win.pages, "KDE", "History"]
            currentIndex: model.indexOf(win.page)
            Keys.onUpPressed: if (currentIndex > 0) win.go(model[currentIndex - 1])
            Keys.onDownPressed: if (currentIndex < count - 1) win.go(model[currentIndex + 1])
            Keys.onReturnPressed: nextItemInFocusChain(true).forceActiveFocus()
            delegate: Rectangle {
                id: entry
                required property string modelData
                required property int index
                readonly property bool on: !win.searching && win.page === modelData
                width: menu.width; height: index === win.pages.length ? 54 : 38
                color: "transparent"
                Rectangle { visible: entry.index === win.pages.length; width: parent.width; height: 1; y: 7; color: Theme.line }
                Rectangle {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 38
                    radius: Theme.radiusInner
                    color: entry.on ? Theme.accent : hover.hovered ? Theme.hover : "transparent"
                    border { width: menu.activeFocus && entry.on ? 2 : 0; color: Theme.text }
                    readonly property color ink: entry.on ? Theme.onAccent : Theme.text
                    Icon { x: 12; anchors.verticalCenter: parent.verticalCenter; size: 18; mono: true; color: parent.ink; source: win.icons[entry.modelData] ?? (entry.modelData === "KDE" ? "applications-system" : "edit-undo-history") }
                    Label { x: 42; anchors.verticalCenter: parent.verticalCenter; color: parent.ink; text: entry.modelData === "KDE" ? qsTr("Computer") : entry.modelData; font.weight: entry.on ? Font.DemiBold : Font.Normal }
                    HoverHandler { id: hover }
                    TapHandler { onTapped: win.go(entry.modelData) }
                }
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData
            }
        }
    }

    // ---- right: the page -------------------------------------------------------------------------------------------------
    Item {
        id: head
        anchors { left: side.right; leftMargin: 16 + 32; right: parent.right; rightMargin: 32; top: parent.top }
        height: 76
        Label { anchors.verticalCenter: parent.verticalCenter; text: win.searching ? qsTr("Results for “%1”").arg(search.text.trim()) : win.page === "KDE" ? qsTr("Computer") : win.page; scaleBy: 1.9; font.weight: Font.DemiBold; width: parent.width - tools.width - 20 }
        Row {
            id: tools
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
            Button {
                icon: "edit-undo"
                enabled: win.history.length > 0
                text: qsTr("Undo")
                tip: win.history.length ? qsTr("Undo: %1").arg(win.history[0].label) : text
                onClicked: Config.undo()
            }
            Button { icon: "edit-redo"; tip: qsTr("Redo"); onClicked: Config.redo() }
        }
    }
    Flickable {
        id: flick
        anchors { left: head.left; leftMargin: -8; right: parent.right; top: head.bottom; bottom: parent.bottom }
        contentHeight: body.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        function reveal(item) {
            const y = item.mapToItem(contentItem, 0, 0).y;
            if (y < contentY + 10) contentY = Math.max(0, y - 40);
            else if (y + item.height > contentY + height - 10) contentY = Math.min(contentHeight - height, y + item.height - height + 40);
        }
        // Follow the keyboard down the page.
        Connections { target: win; function onActiveFocusItemChanged() { const i = win.activeFocusItem; for (let p = i; p; p = p.parent) if (p === body) { flick.reveal(i); break; } } }
        Rectangle {
            parent: flick
            anchors { right: parent.right; rightMargin: 6 }
            width: 4; radius: 2; color: Theme.line
            visible: flick.contentHeight > flick.height + 1
            height: Math.max(30, flick.height * flick.height / flick.contentHeight)
            y: flick.contentY / flick.contentHeight * flick.height
        }

        Column {
            id: body
            x: 8
            width: Math.min(flick.width - 48, 760)
            spacing: 18

            Loader { width: parent.width; active: !win.searching && win.page === "Look"; visible: active; source: "LookCard.qml" }
            Loader { width: parent.width; active: !win.searching && win.page === "KDE"; visible: active; source: "Computer.qml" }
            Loader { width: parent.width; active: !win.searching && win.page === "History"; visible: active; source: "History.qml" }

            Repeater {
                model: {
                    const list = win.searching ? Config.search(search.text.trim()) : win.schema.filter(s => s.page === win.page);
                    const groups = [];
                    for (const s of list) {
                        if (s.hidden) continue;
                        const name = win.searching ? s.page : s.group;
                        let g = groups.find(g => g.name === name);
                        if (!g) groups.push(g = { name: name, items: [] });
                        g.items.push(s);
                    }
                    return groups;
                }
                Card {
                    id: card
                    required property var modelData
                    title: modelData.name
                    Repeater { model: card.modelData.items; SettingRow { required property var modelData; required property int index; s: modelData; first: index === 0; marked: win.target === s.key; Component.onCompleted: if (marked) Qt.callLater(flick.reveal, this) } }
                }
            }
            Label { visible: win.searching && Config.search(search.text.trim()).length === 0; text: qsTr("No setting matches. Try Spotlight for apps and files, or look under Computer."); soft: true; width: parent.width; wrapMode: Text.Wrap }

            Loader { width: parent.width; active: !win.searching && win.page === "Lock and login"; visible: active; source: "LoginCard.qml" }
            Loader { width: parent.width; active: !win.searching && win.page === "Projects"; visible: active; source: "ProjectsCard.qml" }
            Loader { width: parent.width; active: !win.searching && win.page === "Desktop"; visible: active; sourceComponent: Button { text: qsTr("Arrange widgets"); icon: "edit"; onClicked: Launcher.run(["bismuth-ctl", "open", "widgets"]) } }
        }
    }
    onPageChanged: flick.contentY = 0
    Item { id: over; anchors.fill: parent; z: 100 }     // drop-down lists go here
    property alias overlay: over
}
