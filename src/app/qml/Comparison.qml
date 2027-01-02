// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// How often the measure was a yes with one thing and without it.
Column {
    id: one

    required property var modelData // as in YesNoModel

    spacing: 6

    Item {
        width: parent.width
        height: Math.max(name.height, note.height)
        Words {
            id: name
            width: Math.min(implicitWidth, parent.width - note.width - 10)
            text: one.modelData.name
            font.weight: Font.Bold
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Words {
            id: note
            anchors { right: parent.right; baseline: name.baseline }
            width: implicitWidth
            quiet: true
            text: one.modelData.note
            font.pixelSize: 14
        }
    }
    Repeater {
        model: one.modelData.sides
        Item {
            id: side
            required property var modelData
            readonly property real inset: modelData.isPart ? 14 : 0 // a dose, under the days when it was taken
            width: one.width
            height: Math.max(40, words.height + 4)
            Accessible.role: Accessible.StaticText
            Accessible.name: one.modelData.name + ", " + modelData.name + ": " + modelData.percent + ", " + modelData.days
            Column {
                id: words
                x: side.inset
                width: Math.min(124, parent.width * 0.38) - side.inset
                anchors.verticalCenter: parent.verticalCenter
                Words {
                    text: side.modelData.name
                    font.pixelSize: 15
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Words { quiet: true; text: side.modelData.days; font.pixelSize: 13 }
            }
            ShareBar {
                visible: side.modelData.hasDays
                x: words.x + words.width + 10
                width: parent.width - x - 54
                height: side.modelData.isPart ? 10 : 16
                anchors.verticalCenter: parent.verticalCenter
                share: side.modelData.share
            }
            Words {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                width: implicitWidth
                text: side.modelData.percent
                font.weight: side.modelData.isPart ? Font.Normal : Font.Bold
            }
        }
    }
}
