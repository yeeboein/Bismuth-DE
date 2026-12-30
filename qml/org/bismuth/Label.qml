// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Text {
    property real scaleBy: 1
    property bool soft: false
    color: soft ? Theme.soft : Theme.text
    font.family: Theme.font
    font.pointSize: Theme.size * scaleBy
    elide: Text.ElideRight
    textFormat: Text.PlainText
    verticalAlignment: Text.AlignVCenter
}
