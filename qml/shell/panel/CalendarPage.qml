// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

SubPage {
    title: qsTr("Calendar")
    extra: Button { icon: "configure"; tip: qsTr("Date and time settings"); onClicked: { done(); Launcher.kdeSettings("kcm_clock"); } }
    Loader { anchors.horizontalCenter: parent.horizontalCenter; source: "../widgets/calendar.qml" }
}
