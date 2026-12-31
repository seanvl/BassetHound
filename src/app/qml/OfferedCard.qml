// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What is in My data already, for the open project to choose from.
Card {
    id: card

    readonly property var offered: App.myData.offered
    property var ticked: [] // their keys
    property bool all: false
    readonly property int few: 6

    visible: offered.length > 0

    Words {
        text: qsTr("My data")
        font { pixelSize: 21; weight: Font.ExtraBold }
    }
    Words {
        quiet: true
        text: qsTr("You have this already. Pick what this project should use. It stays one and the same: a new "
                 + "entry or a correction counts in every project that uses it.")
    }
    Repeater {
        model: card.all ? card.offered : card.offered.slice(0, card.few)
        Column {
            id: one
            required property var modelData
            width: parent.width
            Tick {
                text: one.modelData.name === "" ? qsTr("(no name)") : one.modelData.name
                checked: card.ticked.includes(one.modelData.key)
                onToggled: {
                    card.ticked = checked ? card.ticked.concat([one.modelData.key])
                                          : card.ticked.filter(key => key !== one.modelData.key)
                    wrong.text = ""
                }
            }
            Words {
                quiet: true
                font.pixelSize: 14
                leftPadding: 36
                text: one.modelData.about
            }
        }
    }
    PushButton {
        visible: !card.all && card.offered.length > card.few
        look: "link"
        text: qsTr("Show all %1").arg(card.offered.length)
        onClicked: card.all = true
    }
    ErrorText { id: wrong }
    PushButton {
        look: App.hasData ? "plain" : "main"
        enabled: card.ticked.length > 0
        text: card.ticked.length > 1 ? qsTr("Use these %1 in this project").arg(card.ticked.length) : qsTr("Use it in this project")
        onClicked: wrong.text = App.useData(card.ticked)
    }
}
