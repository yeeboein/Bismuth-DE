// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// What each project opens. Commands are only run by themselves once you allow them here.
Column {
    id: root
    spacing: 18
    property var list: Projects.list()
    Connections { target: Projects; function onChanged() { root.list = Projects.list(); } }
    function change(p, i, values) {
        const c = JSON.parse(JSON.stringify(p));
        values ? Object.assign(c.windows[i], values) : c.windows.splice(i, 1);
        Projects.update(p.id, c);
        list = Projects.list();
    }
    Card {
        title: qsTr("Your projects")
        Label { visible: root.list.length === 0; width: parent.width; padding: 20; wrapMode: Text.Wrap; soft: true; text: qsTr("None yet. Open the windows you work with on a workspace and press Super+Shift+O.") }
        Repeater {
            model: root.list
            Column {
                id: pro
                required property var modelData
                required property int index
                property bool more: false
                width: parent.width
                Item {
                    width: parent.width; height: 60
                    Rectangle { visible: pro.index > 0; x: 18; width: parent.width - 36; height: 1; color: Theme.line }
                    Icon { x: 18; anchors.verticalCenter: parent.verticalCenter; source: "folder-development"; size: 26 }
                    Column {
                        anchors { left: parent.left; leftMargin: 58; right: buttons.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        Label { width: parent.width; text: pro.modelData.name }
                        Label { width: parent.width; soft: true; scaleBy: 0.9; text: (pro.modelData.open ? qsTr("Open now") + "   " : "") + (pro.modelData.saved ? "" : qsTr("Never opened") + "   ") + (pro.modelData.dir ?? "") }
                    }
                    Row {
                        id: buttons
                        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                        spacing: 6
                        Button { height: 32; visible: !!pro.modelData.saved; text: pro.more ? qsTr("Less") : qsTr("Edit"); onClicked: pro.more = !pro.more }
                        Button { height: 32; primary: true; text: qsTr("Open"); onClicked: Launcher.run(["bismuth-ctl", "project", "open", pro.modelData.id]) }
                    }
                }
                Repeater {
                    model: pro.more ? pro.modelData.windows : []
                    Item {
                        id: part
                        required property var modelData
                        required property int index
                        width: pro.width; height: 46
                        Label { x: 58; width: 120; anchors.verticalCenter: parent.verticalCenter; text: Launcher.info(part.modelData.app).name || part.modelData.app }
                        Label { x: 188; width: parent.width - 188 - tools.width - 24; anchors.verticalCenter: parent.verticalCenter; soft: true; font.family: Config.monoFont; scaleBy: 0.92; text: part.modelData.command || (part.modelData.urls ?? []).join(" ") || part.modelData.title || "" }
                        Row {
                            id: tools
                            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                            spacing: 8
                            Label { visible: !!part.modelData.command; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Run it"); soft: true; scaleBy: 0.9 }
                            Switch { visible: !!part.modelData.command; anchors.verticalCenter: parent.verticalCenter; name: qsTr("Run %1 when the project opens").arg(part.modelData.command); checked: !!part.modelData.allowed; onToggled: on => root.change(pro.modelData, part.index, { allowed: on }) }
                            Button { width: 32; height: 32; flat: true; icon: "window-close"; iconSize: 14; tip: qsTr("Leave this window out"); onClicked: root.change(pro.modelData, part.index, null) }
                        }
                    }
                }
                Button { visible: pro.more; x: 58; height: 32; flat: true; danger: true; text: qsTr("Forget this project (its files stay)"); onClicked: { Projects.remove(pro.modelData.id); root.list = Projects.list(); } }
                Item { visible: pro.more; width: 1; height: 14 }
            }
        }
    }
}
