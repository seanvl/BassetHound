// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Starts something new. The first answer creates it, so nothing is ever left empty.
Card {
    id: card

    property string way: "yesno"
    property var ready: () => true // whether the time of the entry is right
    property var addUp: null // what the user chose, or null for the app's guess
    readonly property bool addsUp: addUp ?? App.log.addsUp(name.text, unit.text)
    readonly property var answers: App.log.answersFor(name.text)

    Words {
        text: qsTr("What is it?")
        font { pixelSize: 21; weight: Font.ExtraBold }
    }
    Field {
        id: name
        width: parent.width
        label: qsTr("Name")
        placeholder: qsTr("Such as Slept well, Coffee or Walk")
        error: App.log.newNameError
    }
    Flow {
        width: parent.width
        spacing: 8
        Repeater {
            model: [["yesno", qsTr("Yes or no")], ["count", qsTr("Count it")], ["scale", qsTr("1 to 10")], ["number", qsTr("A number")], ["note", qsTr("A note")]]
            PushButton {
                required property var modelData
                text: modelData[1]
                chosen: card.way === modelData[0]
                onClicked: {
                    card.way = modelData[0]
                    input.put("")
                }
            }
        }
    }
    Words {
        quiet: true
        font.pixelSize: 14
        text: card.way === "yesno" ? qsTr("One tap is all it takes. You can add more detail later.")
            : card.way === "count" ? qsTr("Tap once each time it happens. The app counts them for each day.")
            : card.way === "scale" ? qsTr("For when yes or no says too little.")
            : card.way === "number" ? qsTr("For what you measure or count, such as hours or steps.")
                                    : qsTr("For words. Notes are kept with the project, but not drawn on the chart.")
    }
    Field {
        id: unit
        visible: card.way === "number"
        width: Math.min(320, parent.width)
        label: qsTr("Unit (optional)")
        placeholder: qsTr("Such as hours or kg")
    }
    Words {
        visible: card.way === "number"
        text: qsTr("When there are several on one day")
    }
    Flow {
        visible: card.way === "number"
        width: parent.width
        spacing: 8
        Repeater {
            model: [[true, qsTr("Add them up")], [false, qsTr("Take the average")]]
            PushButton {
                required property var modelData
                text: modelData[1]
                chosen: card.addsUp === modelData[0]
                onClicked: card.addUp = modelData[0]
            }
        }
    }
    EntryInput {
        id: input
        fill: Theme.back
        width: parent.width
        name: name.text
        way: card.way
        yes: card.answers[0]
        no: card.answers[1]
        options: [1, 2, 3, 4, 5, 6, 7, 8, 9, 10].map(String)
        error: App.log.newValueError
        onGiven: value => {
            if (!card.ready())
                return
            if (App.log.create(name.text, card.way, unit.text, value, card.addsUp))
                App.log.showing = ""
        }
    }
}
