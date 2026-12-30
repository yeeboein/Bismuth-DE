// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// Off until you turn it on and say where: the only thing in Bismuth that goes online by itself.
Row {
    id: root
    padding: 20
    spacing: 14
    property var now: null
    readonly property var place: /^\s*(-?\d+(\.\d+)?)\s*,\s*(-?\d+(\.\d+)?)\s*$/.exec(Config.weatherPlace)
    readonly property bool allowed: Config.weather && place !== null
    onAllowedChanged: if (allowed) load()
    Timer { interval: 1800000; repeat: true; running: root.allowed; triggeredOnStart: true; onTriggered: root.load() }
    function load() {
        const r = new XMLHttpRequest();
        r.onreadystatechange = () => { if (r.readyState === XMLHttpRequest.DONE && r.status === 200) try { root.now = JSON.parse(r.responseText).current; } catch (e) { } };
        r.open("GET", "https://api.open-meteo.com/v1/forecast?current=temperature_2m,weather_code,is_day&latitude=" + place[1] + "&longitude=" + place[3]);
        r.send();
    }
    function icon(c, day) {
        const d = day ? "" : "-night";
        return c === 0 ? "weather-clear" + d : c < 3 ? "weather-few-clouds" + d : c === 3 ? "weather-overcast" : c < 50 ? "weather-fog" : c < 70 || c >= 80 && c < 85 ? "weather-showers" : c < 90 ? "weather-snow" : "weather-storm";
    }
    Icon { source: root.now ? root.icon(root.now.weather_code, root.now.is_day) : "weather-none-available"; size: 56 }
    Column {
        anchors.verticalCenter: parent.verticalCenter
        Label { visible: root.now !== null; text: Math.round(root.now?.temperature_2m ?? 0) + "°"; font.pointSize: 28; font.weight: Font.DemiBold }
        Label { visible: root.now === null; width: 170; wrapMode: Text.Wrap; soft: true; text: root.allowed ? qsTr("Waiting for the forecast") : qsTr("Turn weather on in Settings, Privacy") }
    }
}
