// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// The top of a screen in one row: the way back, the title, and a few quiet words or buttons at the end.
Item {
    id: top

    default property alias buttons: row.data
    property string title
    property string back // where it leads
    property string backName: back // for a screen reader
    property string note: ""
    property bool isNarrow: false

    signal backClicked

    width: parent ? parent.width : 0
    height: Math.max(44, title.height)

    PushButton {
        id: backButton
        look: "link"
        underlined: false
        height: 44
        width: top.isNarrow ? 32 : Math.min(implicitWidth, top.width / 4)
        font.pixelSize: top.isNarrow ? 26 : 16
        text: top.isNarrow ? "\u2039" : "\u2039 " + top.back
        Accessible.name: top.backName
        onClicked: top.backClicked()
    }
    Title {
        id: title
        anchors { left: backButton.right; leftMargin: top.isNarrow ? 0 : 14; right: note.visible ? note.left : row.left; rightMargin: note.visible || row.width > 0 ? 12 : 0 }
        y: lineCount > 1 ? 0 : (44 - height) / 2
        text: top.title
        font.pixelSize: top.isNarrow ? 24 : 26
    }
    Words {
        id: note
        visible: text !== ""
        anchors.right: parent.right
        y: (44 - height) / 2
        width: implicitWidth
        quiet: true
        wrapMode: Text.NoWrap
        text: top.note
        font { pixelSize: 15; weight: Font.DemiBold }
    }
    Row {
        id: row
        anchors.right: parent.right
        spacing: 8
    }
}
