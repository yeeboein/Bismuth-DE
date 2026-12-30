// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// The parts of an operating system's own page that aren't plain settings: words, buttons, and QML of its own.
Column {
    id: root
    property var page: ({})
    spacing: 18
    Label { width: parent.width; visible: text !== ""; text: root.page.text ?? ""; soft: true; wrapMode: Text.Wrap }
    Loader {
        width: parent.width
        visible: status === Loader.Ready
        source: root.page.qml ? "file://" + root.page.qml : ""
    }
    Label { visible: !!root.page.qml && width > 0 && root.children[1]?.status === Loader.Error; text: qsTr("This part doesn't load: %1").arg(root.page.qml ?? ""); color: Theme.bad; width: parent.width; wrapMode: Text.Wrap }
    Card {
        visible: (root.page.actions ?? []).length > 0
        Repeater {
            model: root.page.actions ?? []
            Item {
                id: row
                required property var modelData
                required property int index
                width: root.width; height: Math.max(60, words.height + 26)
                Rectangle { visible: row.index > 0; x: 18; width: parent.width - 36; height: 1; color: Theme.line }
                Column {
                    id: words
                    x: 18; anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - press.width - 60
                    Label { width: parent.width; text: row.modelData.label ?? ""; wrapMode: Text.Wrap }
                    Label { width: parent.width; visible: text !== ""; text: row.modelData.help ?? ""; soft: true; scaleBy: 0.9; wrapMode: Text.Wrap }
                }
                Button {
                    id: press
                    anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter }
                    text: row.modelData.button ?? qsTr("Open"); icon: row.modelData.icon ?? ""
                    onClicked: Launcher.run(row.modelData.admin ? ["pkexec", ...row.modelData.command] : row.modelData.command)
                }
            }
        }
    }
}
