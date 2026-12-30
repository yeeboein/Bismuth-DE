// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.plasma.private.brightnesscontrolplugin

QtObject {
    id: root
    readonly property ScreenBrightnessControl control: ScreenBrightnessControl { isSilent: true }
    readonly property bool available: control.isBrightnessAvailable
    // The first screen is the one the slider moves; the rest follow by the same amount.
    property var screens: []
    readonly property Instantiator watch: Instantiator {
        model: root.control.displays
        delegate: QtObject {
            required property var model
            readonly property string name: model.displayName ?? ""
            readonly property int value: model.brightness ?? 0
            readonly property int max: model.maxBrightness ?? 1
            onValueChanged: Qt.callLater(root.read)
        }
        onObjectAdded: Qt.callLater(root.read)
        onObjectRemoved: Qt.callLater(root.read)
    }
    property real value: 0
    function read() {
        const out = [];
        for (let i = 0; i < watch.count; i++) out.push(watch.objectAt(i));
        screens = out;
        value = out.length ? out[0].value / Math.max(1, out[0].max) : 0;
    }
    function set(v) { for (const s of screens) control.setBrightness(s.name, Math.max(1, Math.round(v * s.max))); }

    readonly property var nightInhibitor: NightLightInhibitor
}
