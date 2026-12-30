// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

Column {
    id: root
    property string title
    default property alias content: inside.data
    width: parent?.width ?? 0
    spacing: 8
    Label { visible: root.title !== ""; leftPadding: 4; text: root.title; soft: true; font.weight: Font.DemiBold }
    Rectangle {
        width: parent.width
        height: inside.implicitHeight
        radius: Theme.radius
        color: Theme.surface
        border { width: 1; color: Theme.line }
        Column { id: inside; width: parent.width }
    }
}
