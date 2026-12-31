// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What the user logs most, each with its answers right there. These entries are for now.
Card {
    id: card

    property var things: []

    Words {
        text: qsTr("One tap")
        font { pixelSize: 21; weight: Font.ExtraBold }
    }
    Words {
        visible: card.things.length === 0
        quiet: true
        text: qsTr("Nothing here yet.")
    }
    Repeater {
        model: card.things.length
        Item {
            id: row
            required property int index
            readonly property var thing: card.things[index] ?? ({ key: "", name: "", way: "", yes: "", no: "", today: "", last: "", error: "", warns: false })
            // On a phone, long answers go below the name.
            readonly property bool wide: answers.implicitWidth + 130 < width
            width: parent.width
            height: wide ? Math.max(words.height, answers.height) : words.height + 8 + answers.height

            Column {
                id: words
                width: row.wide ? parent.width - answers.width - 12 : parent.width
                y: row.wide ? (parent.height - height) / 2 : 0
                Words {
                    text: row.thing.name
                    font.weight: Font.Bold
                }
                Words {
                    quiet: true
                    font.pixelSize: 14
                    text: row.thing.error !== "" ? row.thing.error : row.thing.way === "count" ? row.thing.today : row.thing.last
                    visible: text !== ""
                }
            }
            Row {
                id: answers
                x: row.wide ? row.width - width : 0
                y: row.wide ? (row.height - height) / 2 : row.height - height
                spacing: 8
                Repeater {
                    // Where there is a warning first, one tap is not enough.
                    model: row.thing.warns ? [["", qsTr("Choose")]] : row.thing.way === "yesno" ? [["yes", row.thing.yes], ["no", row.thing.no]]
                        : row.thing.way === "count" ? [["1", qsTr("Add one")]] : [["", qsTr("Choose")]]
                    PushButton {
                        required property var modelData
                        text: modelData[1]
                        Accessible.name: qsTr("%1: %2").arg(row.thing.name).arg(modelData[1])
                        onClicked: modelData[0] === "" ? App.log.showing = row.thing.key : App.log.log(row.thing.key, modelData[0])
                    }
                }
            }
        }
    }
    PushButton {
        look: "link"
        text: qsTr("Choose what is here")
        onClicked: App.log.showing = "tap"
    }
}
