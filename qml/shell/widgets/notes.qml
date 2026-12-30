// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.bismuth

// The newest lines of ~/Documents/Notes.md, which Spotlight's "note ..." adds to.
Column {
    padding: 18
    spacing: 6
    Label { text: qsTr("Notes"); font.weight: Font.DemiBold; scaleBy: 1.1 }
    Repeater { model: System.notes; Label { required property string modelData; width: 260; text: modelData; wrapMode: Text.Wrap; maximumLineCount: 3 } }
    Label { visible: System.notes.length === 0; width: 260; soft: true; wrapMode: Text.Wrap; text: qsTr("Type “note call mum” in Spotlight.") }
}
