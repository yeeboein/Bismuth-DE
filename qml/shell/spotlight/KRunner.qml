// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth
import org.kde.milou as Milou

// Everything KDE's own search knows: units and currencies, bookmarks, the dictionary, terminated apps, plugins.
Item {
    id: root
    property alias query: model.queryString
    property var results: []
    function run(row) { model.run(model.index(row, 0)); }
    Milou.ResultsModel { id: model; limit: 6 }
    Instantiator {
        id: rows
        model: model
        delegate: QtObject {
            required property var model
            required property int index
            readonly property var result: ({ title: model.display ?? "", sub: model.subtext ?? "", icon: model.decoration ?? "", tag: model.category ?? "", kind: "krunner", value: index })
        }
        onObjectAdded: collect.restart()
        onObjectRemoved: collect.restart()
    }
    Connections { target: model; function onDataChanged() { collect.restart(); } function onModelReset() { collect.restart(); } }
    Timer {
        id: collect
        interval: 30
        onTriggered: {
            const out = [];
            for (let i = 0; i < rows.count && out.length < 12; i++) { const o = rows.objectAt(i); if (/[\p{L}\p{N}\p{S}]/u.test(o?.result.title ?? "")) out.push(o.result); }
            root.results = root.query ? out : [];
        }
    }
}
