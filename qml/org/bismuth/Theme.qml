// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// One place for colours, corners, type and timing. Nothing in Bismuth picks its own.
QtObject {
    id: root
    // Folder and app icons are drawn in the accent too. They're asked for again once KDE's colours have changed.
    property bool freshIcons: true
    readonly property string iconLook: String(c.accent) + Look.dark + Config.iconTheme
    onIconLookChanged: iconWait.restart()
    property Timer iconWait: Timer { interval: 900; onTriggered: { root.freshIcons = false; Qt.callLater(() => root.freshIcons = true); } }

    readonly property var c: Look.colors
    readonly property color bg: c.bg
    readonly property color surface: c.surface
    readonly property color raised: c.raised
    readonly property color hover: c.hover
    readonly property color line: c.line
    readonly property color text: c.text
    readonly property color soft: c.soft
    readonly property color accent: c.accent
    readonly property color accentText: c.accentText
    readonly property color onAccent: c.onAccent
    readonly property color good: c.good
    readonly property color warn: c.warn
    readonly property color bad: c.bad
    readonly property color panel: Qt.alpha(c.bg, glass ? Config.panelOpacity / 100 : 1)

    property bool glass: true     // off where the compositor can't blur: see-through without blur is unreadable

    readonly property int radius: Config.cornerRadius
    readonly property int border: Config.borderWidth
    readonly property color borderColor: Config.borderColor !== "" ? Config.borderColor : Qt.alpha(line, 0.8)
    readonly property int radiusInner: Math.max(0, Math.round(radius * 0.65))   // things inside a panel
    readonly property int duration: Look.duration
    readonly property int easing: Easing.OutCubic

    readonly property string font: Look.fontFamily
    readonly property real size: Look.fontSize
    readonly property int row: Math.round(size * 4)   // height of a comfortable line of controls

    // Corners of something inside a panel: a little tighter, but still clearly the same shape.
    function inner(padding: real): real { return Math.max(Math.round(radius * 0.6), radius - padding); }
}
