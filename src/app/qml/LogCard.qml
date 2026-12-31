// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One thing that can be logged, with the answers right on it.
Card {
    id: card

    required property var thing
    property bool choosing: false // how it is logged
    signal entriesAsked()

    Words {
        text: card.thing.name
        font { pixelSize: 21; weight: Font.ExtraBold }
    }
    EntryInput {
        id: input
        width: parent.width
        name: card.thing.name
        way: card.thing.way
        yes: card.thing.yes
        no: card.thing.no
        options: card.thing.options
        unit: card.thing.unit
        error: card.thing.error
        onGiven: value => {
            if (App.log.log(card.thing.key, value))
                input.put("")
        }
    }
    Row {
        visible: card.thing.saved !== ""
        width: parent.width
        spacing: 12
        Words {
            id: saved
            width: Math.min(implicitWidth, parent.width - (undo.visible ? undo.width + 12 : 0))
            anchors.verticalCenter: parent.verticalCenter
            text: card.thing.saved
            font.weight: Font.Bold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        PushButton {
            id: undo
            visible: card.thing.canUndo
            look: "link"
            text: qsTr("Undo")
            onClicked: App.log.undo()
        }
    }
    Words {
        visible: card.thing.saved === "" && text !== ""
        quiet: true
        font.pixelSize: 14
        text: card.thing.last
    }
    Flow {
        width: parent.width
        spacing: 18
        PushButton {
            look: "link"
            text: qsTr("See entries")
            Accessible.name: qsTr("See the entries of %1").arg(card.thing.name)
            onClicked: card.entriesAsked()
        }
        PushButton {
            look: "link"
            visible: card.thing.ways.length > 0
            text: card.thing.way === "yesno" ? qsTr("Add more detail") : qsTr("Change the detail")
            Accessible.name: text + ", " + card.thing.name
            onClicked: card.choosing = !card.choosing
        }
    }
    Column {
        visible: card.choosing && card.thing.ways.length > 0
        width: parent.width
        spacing: 10
        Flow {
            width: parent.width
            spacing: 8
            Repeater {
                model: card.thing.ways
                PushButton {
                    required property var modelData
                    text: modelData.name
                    chosen: modelData.chosen
                    onClicked: App.log.setWay(card.thing.key, modelData.way)
                }
            }
        }
        Words {
            quiet: true
            font.pixelSize: 14
            text: qsTr("What you logged before stays as it was, and you can switch back at any time.")
        }
    }
}
