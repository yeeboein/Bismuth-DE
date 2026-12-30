// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import org.bismuth

Item {
    id: root
    property string picture
    property string name
    implicitWidth: 88
    implicitHeight: 88
    Rectangle { id: shape; anchors.fill: parent; radius: Math.min(width / 2, Theme.radius * 2); color: Theme.accent; layer.enabled: true }
    Label { anchors.centerIn: parent; visible: photo.status !== Image.Ready; text: root.name.slice(0, 1).toUpperCase(); color: Theme.onAccent; scaleBy: 3; font.weight: Font.DemiBold }
    Image { id: photo; anchors.fill: parent; source: root.picture; visible: false; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(256, 256) }
    MultiEffect { anchors.fill: parent; visible: photo.status === Image.Ready; source: photo; maskEnabled: true; maskSource: shape; maskThresholdMin: 0.5; maskSpreadAtMin: 1 }
}
