// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// On the chart after an import: what came in, and what the user said about it.
Card {
    id: card

    visible: App.wizard.summary !== ""
    property bool canFold: false // where it would push the chart away
    property bool isOpen: false
    readonly property bool isFolded: canFold && !isOpen
    signal yourDataWanted()

    Words {
        text: App.wizard.summary
        font { pixelSize: 21; weight: Font.ExtraBold }
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    Repeater {
        model: card.isFolded ? [] : App.wizard.answers
        Item {
            id: row
            required property var modelData
            width: parent.width
            height: Math.max(said.height, change.visible ? change.height : 0)
            Column {
                id: said
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - (change.visible ? change.width + 12 : 0)
                Words {
                    quiet: true
                    font.pixelSize: 14
                    text: row.modelData.question
                }
                Words {
                    text: row.modelData.answer
                    font.weight: Font.DemiBold
                }
            }
            PushButton {
                id: change
                visible: row.modelData.canChange
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                fill: Theme.back
                text: qsTr("Change")
                Accessible.name: qsTr("Change: %1").arg(row.modelData.question)
                onClicked: App.changeAnswer(row.modelData.step)
            }
        }
    }
    Words {
        visible: !card.isFolded
        quiet: true
        font.pixelSize: 15
        text: qsTr("Everything that came in is kept. What isn't on the chart waits under %1.").arg(App.layerListName)
    }
    Flow {
        width: parent.width
        spacing: 10
        PushButton {
            text: qsTr("OK")
            fill: Theme.back
            onClicked: App.wizard.dismiss()
        }
        PushButton {
            visible: card.isFolded && App.wizard.answers.length > 0
            text: qsTr("See my answers")
            fill: Theme.back
            onClicked: card.isOpen = true
        }
        PushButton {
            visible: !card.isFolded
            fill: Theme.back
            text: App.layerListName
            onClicked: card.yourDataWanted()
        }
    }
}
