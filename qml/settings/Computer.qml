// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// Every page KDE's System Settings has on this computer, found by itself: also the ones other programs add.
Column {
    id: root
    spacing: 18
    readonly property var about: Config.distro().about
    readonly property var groups: {
        const out = [], hidden = Config.distro().hiddenPages;
        for (const m of Finder.kdeModules()) {
            if (hidden.includes(m.id)) continue;
            let g = out.find(g => g.name === m.group);
            if (!g) out.push(g = { name: m.group, weight: m.weight, items: [] });
            g.items.push(m);
        }
        return out.sort((a, b) => a.weight - b.weight);
    }
    Card {
        visible: !!root.about.name
        Item {
            width: parent.width; height: Math.max(logo.height, words.height) + 32
            Image { id: logo; x: 18; y: 16; width: visible ? 64 : 0; height: visible ? 64 : 0; visible: !!root.about.logo; source: root.about.logo?.startsWith("/") ? "file://" + root.about.logo : ""; fillMode: Image.PreserveAspectFit; sourceSize: Qt.size(128, 128) }
            Column {
                id: words
                anchors { left: logo.right; leftMargin: logo.visible ? 18 : 0; right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter }
                spacing: 6
                Label { text: (root.about.name ?? "") + (root.about.version ? " " + root.about.version : ""); scaleBy: 1.4; font.weight: Font.DemiBold }
                Label { visible: text !== ""; width: parent.width; wrapMode: Text.Wrap; soft: true; text: root.about.text ?? "" }
                Row {
                    spacing: 8
                    Button { visible: !!root.about.website; text: qsTr("Website"); onClicked: Launcher.open(root.about.website) }
                    Button { visible: !!root.about.support; text: qsTr("Get help"); onClicked: Launcher.open(root.about.support) }
                }
            }
        }
    }
    Label { width: parent.width; wrapMode: Text.Wrap; soft: true; text: qsTr("These pages belong to KDE and open in a window of their own. Undo here doesn't cover them; each has its own Reset.") }
    Repeater {
        model: root.groups
        Card {
            id: card
            required property var modelData
            title: modelData.name
            Item {
                width: parent.width; height: flow.height + 20
                Flow {
                    id: flow
                    x: 10; y: 10; width: parent.width - 20
                    Repeater {
                        model: card.modelData.items
                        Rectangle {
                            id: it
                            required property var modelData
                            width: Math.floor(flow.width / 2); height: 44; radius: Theme.inner(10)
                            color: area.containsMouse ? Theme.hover : "transparent"
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: modelData.title
                            Keys.onReturnPressed: Launcher.kdeSettings(modelData.id)
                            Keys.onSpacePressed: Launcher.kdeSettings(modelData.id)
                            Icon { x: 12; anchors.verticalCenter: parent.verticalCenter; source: it.modelData.icon || "configure"; size: 22 }
                            Label { x: 46; width: parent.width - 56; anchors.verticalCenter: parent.verticalCenter; text: it.modelData.title }
                            MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: Launcher.kdeSettings(it.modelData.id) }
                            FocusRing { }
                        }
                    }
                }
            }
        }
    }
    Button { text: qsTr("Open KDE's System Settings"); icon: "configure"; onClicked: Launcher.app("systemsettings.desktop") }
    Label { text: qsTr("Bismuth %1").arg(appVersion); soft: true; scaleBy: 0.9 }
}
