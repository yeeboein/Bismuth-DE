// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.notificationmanager as NM
import "../services"

// One notification or file copy, on screen or in the list.
Rectangle {
    id: root
    required property int index
    required property var model
    required property var source
    property bool popup: false
    readonly property var at: source.index(index, 0)
    readonly property bool job: model.type === NM.Notifications.JobType
    readonly property bool critical: model.urgency === NM.Notifications.CriticalUrgency
    readonly property bool call: String(model.category ?? "").startsWith("call")
    height: content.height + 24
    radius: Theme.inner(6)
    color: popup ? "transparent" : hover.hovered || activeFocus ? Theme.hover : Theme.raised
    activeFocusOnTab: !popup
    Accessible.role: popup ? Accessible.AlertMessage : Accessible.ListItem
    Accessible.name: (model.applicationName ?? "") + ". " + (model.summary ?? "") + ". " + String(model.body ?? "").replace(/<[^>]*>/g, "")
    Keys.onReturnPressed: open()
    Keys.onDeletePressed: source.close(at)

    function open() { if (model.hasDefaultAction) source.invokeDefaultAction(at, NM.Notifications.Close); else if (popup) source.close(at); }
    // Counting starts over whenever the pointer leaves.
    Timer {
        running: root.popup && !hover.hovered && !root.critical && !root.call && !(root.job && root.model.jobState === NM.Notifications.JobStateRunning)
        interval: (root.model.timeout > 0 ? Math.max(1500, root.model.timeout) : Config.notifSeconds * 1000)
        onTriggered: root.source.expire(root.at)
    }
    HoverHandler { id: hover }
    TapHandler { onTapped: root.open() }
    TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: root.source.close(root.at) }
    FocusRing { }

    Icon {
        id: pic
        visible: Config.notifIcons
        x: 12; y: 13; size: visible ? 36 : 0
        source: root.model.image && String(root.model.image) !== "" ? root.model.image : root.model.iconName || root.model.applicationIconName || (root.job ? "document-save" : "dialog-information")
    }
    Column {
        id: content
        anchors { left: pic.right; leftMargin: 12; right: parent.right; rightMargin: 12; top: parent.top; topMargin: 12 }
        spacing: 4
        Row {
            width: parent.width
            spacing: 8
            Label { id: title; text: root.model.summary ?? ""; font.weight: Font.DemiBold; width: Math.min(implicitWidth, parent.width - from.width - x1.width - 16) }
            Label { id: from; text: root.model.applicationName ?? ""; soft: true; scaleBy: 0.88; width: Math.min(implicitWidth, 110); height: title.height }
            Item { width: Math.max(0, parent.width - title.width - from.width - x1.width - 24); height: 1 }
            Button { id: x1; width: 22; height: 22; flat: true; iconSize: 14; icon: "window-close"; tip: qsTr("Dismiss"); activeFocusOnTab: false; opacity: hover.hovered || root.activeFocus ? 1 : 0; onClicked: root.source.close(root.at) }
        }
        Label {
            width: parent.width
            visible: text !== ""
            text: root.model.body ?? ""
            textFormat: Text.StyledText     // bold and links only: no pictures, so nothing is fetched from the internet
            wrapMode: Text.Wrap
            maximumLineCount: root.popup ? 4 : 6
            soft: true
            linkColor: Theme.accentText
            onLinkActivated: l => Launcher.open(l)
        }
        Rectangle {
            visible: root.job && root.model.jobState !== NM.Notifications.JobStateStopped
            width: parent.width; height: 6; radius: 3; color: Theme.line
            Rectangle { width: parent.width * (root.model.percentage ?? 0) / 100; height: 6; radius: 3; color: Theme.accent }
        }
        Row {
            visible: root.job && root.model.jobState !== NM.Notifications.JobStateStopped
            spacing: 6
            Button { visible: !!root.model.suspendable; text: root.model.jobState === NM.Notifications.JobStateSuspended ? qsTr("Resume") : qsTr("Pause"); onClicked: root.model.jobState === NM.Notifications.JobStateSuspended ? root.source.resumeJob(root.at) : root.source.suspendJob(root.at) }
            Button { visible: !!root.model.killable; text: qsTr("Cancel"); onClicked: root.source.killJob(root.at) }
        }
        Flow {
            width: parent.width
            spacing: 6
            visible: actions.count > 0
            topPadding: 4
            Repeater {
                id: actions
                model: root.model.actionLabels ?? []
                Button {
                    required property string modelData
                    required property int index
                    readonly property string action: root.model.actionNames?.[index] ?? ""
                    text: modelData
                    primary: root.call && /accept|answer/i.test(action + modelData)
                    danger: root.call && /decline|reject|hang/i.test(action + modelData)
                    onClicked: root.source.invokeAction(root.at, action, NM.Notifications.Close)
                }
            }
        }
        Row {
            visible: !!root.model.hasReplyAction && !root.popup
            width: parent.width
            spacing: 6
            Field { id: reply; width: parent.width - send.width - 6; placeholder: root.model.replyPlaceholderText || qsTr("Reply"); onAccepted: send.clicked() }
            Button { id: send; text: qsTr("Send"); primary: true; onClicked: if (reply.text) root.source.reply(root.at, reply.text, NM.Notifications.Close) }
        }
    }
}
