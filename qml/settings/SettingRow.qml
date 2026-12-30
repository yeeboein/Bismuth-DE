// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import org.bismuth

// One setting with the control that suits its type.
Item {
    id: root
    property var s: ({})
    property bool first: false
    property bool marked: false
    readonly property var value: Config[s.key]
    readonly property bool wide: s.type === "list" || (s.type === "choice" && (s.optionLabels ?? s.options ?? []).join("").length + 4 * s.options.length > 44) || s.type === "color" || width < 520
    width: parent?.width ?? 0
    // Some settings only mean something together with another.
    readonly property bool fits: { const w = s.when; if (w) for (const k in w) if (!w[k].includes(Config[k])) return false; return true; }
    readonly property bool locked: Config.isLocked(s.key)
    visible: fits
    implicitHeight: Math.max(60, wide ? words.height + control.height + 40 : Math.max(words.height, control.height) + 26)
    function set(v) { Config.set(s.key, v); }
    readonly property bool changed: { root.value; return Config.isChanged(s.key); }

    Rectangle { visible: !root.first; x: 18; width: parent.width - 36; height: 1; color: Theme.line }
    Rectangle {
        anchors { fill: parent; margins: 4 }
        radius: Theme.inner(4)
        color: "transparent"
        border { width: 2; color: Theme.accentText }
        opacity: root.marked ? 1 : 0
        SequentialAnimation on opacity { running: root.marked; PauseAnimation { duration: 1600 } NumberAnimation { to: 0; duration: 500 } }
    }
    Column {
        id: words
        x: 18
        y: root.wide ? 14 : (root.height - height) / 2
        width: root.wide ? parent.width - 80 : parent.width - control.width - 76
        spacing: 2
        Label { width: parent.width; text: root.s.label ?? ""; wrapMode: Text.Wrap }
        Label { width: parent.width; visible: text !== ""; text: root.locked ? qsTr("Set by your system.") : root.s.help ?? ""; soft: true; scaleBy: 0.9; wrapMode: Text.Wrap }
    }
    Button {
        visible: root.changed && !root.locked
        anchors { right: parent.right; rightMargin: 10; top: root.wide ? parent.top : undefined; topMargin: 10; verticalCenter: root.wide ? undefined : parent.verticalCenter }
        width: 28; height: 28; flat: true; icon: "edit-clear-history"; iconSize: 16
        tip: qsTr("Back to the default for %1").arg(root.s.label)
        onClicked: Config.reset(root.s.key)
    }
    Loader {
        id: control
        enabled: !root.locked
        opacity: enabled ? 1 : 0.5
        x: root.wide ? 18 : parent.width - width - 46
        y: root.wide ? words.y + words.height + 12 : (root.height - height) / 2
        width: root.wide ? parent.width - 64 : implicitWidth
        sourceComponent: ({ bool: toggle, int: number, choice: choice, color: colour, font: font, icons: icons, cursors: cursors, file: path, folder: path, list: list })[root.s.type] ?? words_
    }

    Component { id: toggle; Switch { name: root.s.label; checked: root.value === true; onToggled: on => root.set(on) } }
    Component {
        id: number
        Row {
            spacing: 12
            Slider {
                width: 210; anchors.verticalCenter: parent.verticalCenter
                name: root.s.label
                step: root.s.step ? root.s.step / (root.s.max - root.s.min) : 1 / Math.min(100, root.s.max - root.s.min)
                value: (root.value - root.s.min) / (root.s.max - root.s.min)
                onMoved: v => { const st = root.s.step ?? 1; root.set(Math.round((root.s.min + v * (root.s.max - root.s.min)) / st) * st); }
            }
            Label { width: 58; horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter; text: root.s.special?.[root.value] ?? root.value + (root.s.unit ? (root.s.unit === "%" ? "" : " ") + root.s.unit : ""); font.features: ({ "tnum": 1 }) }
        }
    }
    Component {
        id: choice
        Grid {
            spacing: 6
            columns: root.wide && root.width < 520 ? 2 : 9
            Repeater {
                model: root.s.options
                Button {
                    required property string modelData
                    required property int index
                    text: root.s.optionLabels?.[index] ?? modelData
                    primary: root.value === modelData
                    height: 34
                    onClicked: root.set(modelData)
                }
            }
        }
    }
    Component {
        id: colour
        Flow {
            spacing: 8
            Button { visible: !!root.s.optional; height: 34; text: qsTr("Automatic"); primary: root.value === ""; onClicked: root.set("") }
            Repeater {
                model: ["#3fb8a9", "#4c9be8", "#7c83f2", "#b07cf0", "#e276b4", "#ee6b6e", "#f08a4b", "#e0b040", "#8bbf56", "#8f9aa8"]
                Rectangle {
                    id: dot
                    required property string modelData
                    width: 34; height: 34; radius: Theme.radiusInner
                    color: modelData
                    border { width: String(root.value).toLowerCase() === modelData ? 3 : 0; color: Theme.text }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData
                    Keys.onSpacePressed: root.set(modelData)
                    Keys.onReturnPressed: root.set(modelData)
                    TapHandler { onTapped: root.set(dot.modelData) }
                    FocusRing { }
                }
            }
            Field { width: 110; height: 34; text: root.value; onAccepted: root.set(text) }
            Button { height: 34; text: qsTr("Pick…"); onClicked: { pick.selectedColor = root.value || Theme.accent; pick.open(); } }
            ColorDialog { id: pick; onAccepted: root.set(String(selectedColor)) }
        }
    }
    Component { id: font; Picker { name: root.s.label; text: root.value || qsTr("Automatic"); options: () => (root.s.default === "" ? [{ text: qsTr("Automatic"), value: "" }] : []).concat(System.fonts(root.s.key === "monoFont").map(f => ({ text: f, value: f, family: f }))); onPicked: v => root.set(v) } }
    Component { id: icons; Picker { name: root.s.label; readonly property var all: System.iconThemes(); text: all.find(t => t.id === root.value)?.name ?? root.value; options: () => all.map(t => ({ text: t.name, value: t.id })); onPicked: v => root.set(v) } }
    Component { id: cursors; Picker { name: root.s.label; readonly property var all: System.cursorThemes(); text: all.find(t => t.id === root.value)?.name ?? root.value; options: () => all.map(t => ({ text: t.name, value: t.id })); onPicked: v => root.set(v) } }
    Component {
        id: path
        Row {
            spacing: 8
            Label { anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, 200); elide: Text.ElideLeft; soft: true; text: String(root.value || qsTr("None")).replace(/^.*\/(?=.)/, "") }
            Button { height: 34; text: qsTr("Choose…"); onClicked: root.s.type === "folder" ? folder.open() : file.open() }
            FileDialog { id: file; nameFilters: [qsTr("Pictures (*.png *.jpg *.jpeg *.webp *.avif *.jxl)")]; onAccepted: { root.set(decodeURIComponent(String(selectedFile).replace("file://", ""))); if (root.s.key === "wallpaperFile") Config.set("wallpaperStyle", "picture"); } }
            FolderDialog { id: folder; onAccepted: root.set(decodeURIComponent(String(selectedFolder).replace("file://", ""))) }
        }
    }
    Component {
        id: words_
        Field { width: 240; text: root.value ?? ""; placeholder: root.s.placeholder ?? ""; onAccepted: root.set(text); input.onEditingFinished: if (text !== root.value) root.set(text) }
    }
    Component { id: list; ListEditor { key: root.s.key; options: root.s.options ?? []; labels: root.s.optionLabels ?? []; items: root.value ?? []; onEdited: v => root.set(v) } }
}
