// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.notificationmanager as NM
import org.bismuth

QtObject {
    id: root
    readonly property NM.Settings settings: NM.Settings { }
    readonly property bool focus: until.getTime() > Date.now() || settings.fullscreenFocused && Config.focusFullscreen || quiet
    readonly property date until: isNaN(settings.notificationsInhibitedUntil) ? new Date(0) : settings.notificationsInhibitedUntil
    property bool quiet: false      // inside the hours you set

    function setFocus(on) {
        const d = new Date();
        if (on) d.setFullYear(d.getFullYear() + 1);
        settings.notificationsInhibitedUntil = on ? d : undefined;
        settings.save();
    }
    function checkHours() {
        const m = /^\s*(\d{1,2}):(\d{2})\s*[-–]\s*(\d{1,2}):(\d{2})\s*$/.exec(Config.focusHours);
        if (!m) { quiet = false; return; }
        const n = new Date(), t = n.getHours() * 60 + n.getMinutes(), a = m[1] * 60 + +m[2], b = m[3] * 60 + +m[4];
        quiet = a < b ? t >= a && t < b : t >= a || t < b;
    }
    readonly property Timer hours: Timer {
        interval: 60000; repeat: true; triggeredOnStart: true
        running: Config.focusHours !== ""
        onRunningChanged: if (!running) root.quiet = false
        onTriggered: root.checkHours()
    }

    // In the KDE layout Plasma shows notifications, and the models below would take that job from it.
    property Component historyModel: Component {
        NM.Notifications {   // everything still worth seeing, newest first
            showExpired: true
            showDismissed: true
            showJobs: true
            sortMode: NM.Notifications.SortByDate
            groupMode: NM.Notifications.GroupDisabled
            limit: 60
        }
    }
    property Component popupModel: Component {
        NM.Notifications {   // what should be on screen now
            showExpired: false
            showDismissed: false
            showJobs: true
            showAddedDuringInhibition: false
            sortMode: NM.Notifications.SortByDate
            groupMode: NM.Notifications.GroupDisabled
            limit: Config.notifMax
            urgencies: root.focus ? (Config.focusCritical ? NM.Notifications.CriticalUrgency : 0) : NM.Notifications.LowUrgency | NM.Notifications.NormalUrgency | NM.Notifications.CriticalUrgency
        }
    }
    readonly property var history: KdeLayout ? null : historyModel.createObject(root)
    readonly property var popups: KdeLayout ? null : popupModel.createObject(root)
    // Ones that came and went without being looked at.
    readonly property int unread: history?.unreadNotificationsCount ?? 0
    function seen() { if (history) history.lastRead = new Date(); }
    // The model's own count doesn't always say when it changes.
    readonly property Instantiator counter: Instantiator { model: root.popups; delegate: QtObject { } }
    readonly property int waiting: counter.count
    readonly property int job: NM.Notifications.JobType
    readonly property int critical: NM.Notifications.CriticalUrgency
    function clear() { history?.clear(NM.Notifications.ClearExpired); }
}
