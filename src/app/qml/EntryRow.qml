// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One entry in the list: its day, its time and what it says. Tap it to correct it.
AbstractButton {
    id: row

    property var cells: [] // as EntryList.Cell says
    property real timeWidth: 74
    readonly property string from: cells[EntryList.From] ?? ""
    readonly property int level: Number(cells[EntryList.Level] ?? -1)
    signal picked(int place)

    height: from !== "" ? 58 : 46
    Accessible.role: Accessible.Button
    Accessible.name: [cells[EntryList.Value], cells[EntryList.DayText], cells[EntryList.Time], from].filter(part => (part ?? "") !== "").join(", ")
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    onClicked: picked(Number(cells[EntryList.Place]))
    text: cells[EntryList.Value] ?? ""

    background: Item {
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Rectangle {
            x: -8
            width: parent.width + 8
            height: parent.height
            radius: 12
            color: row.hovered ? Theme.soft : "transparent"
            border { width: row.visualFocus ? 3 : 0; color: Theme.focus }
        }
    }
    contentItem: Item {
        Words {
            id: day
            width: 66
            anchors.verticalCenter: parent.verticalCenter
            text: row.cells[EntryList.DayText] ?? ""
            wrapMode: Text.NoWrap
            font { pixelSize: 15; weight: Font.DemiBold }
        }
        Words {
            id: time
            anchors { left: day.right; verticalCenter: parent.verticalCenter }
            width: row.timeWidth
            quiet: true
            text: row.cells[EntryList.Time] ?? ""
            wrapMode: Text.NoWrap
            font.pixelSize: 15
        }
        Rectangle {
            id: dot
            visible: row.level >= 0
            anchors { left: time.right; verticalCenter: parent.verticalCenter }
            width: 14
            height: 14
            radius: 7
            color: Theme.levelColor(Math.max(0, row.level))
        }
        Column {
            anchors { left: time.right; leftMargin: dot.visible ? 24 : 0; right: next.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            Words {
                text: row.text
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
            }
            Words {
                visible: row.from !== ""
                quiet: true
                text: row.from
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.pixelSize: 14
            }
        }
        Chevron {
            id: next
            anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
        }
    }
}
