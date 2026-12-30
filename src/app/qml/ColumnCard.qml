// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One column: what the app thinks it is, and the choices that go with that.
Card {
    id: card

    required property int index
    required property string name
    required property string unit
    required property int kind
    required property int combine
    required property string low
    required property string high
    required property string why
    required property var kinds
    required property string nameError
    required property string scaleError
    required property string key

    signal deleteAsked()

    // These are in the order that the app keeps them in.
    readonly property var kindNames: [qsTr("Mood"), qsTr("Number"), qsTr("Yes or no"),
        qsTr("Category"), qsTr("Note"), qsTr("Leave it out")]
    readonly property bool isMood: kind === 0
    readonly property bool isNumber: kind === 1
    readonly property bool isLeftOut: kind === 5
    readonly property real half: width < 560 ? width - 40 : (width - 52) / 2

    Words {
        text: card.name === "" ? qsTr("(no name)") : card.name
        font { pixelSize: 21; weight: Font.ExtraBold }
        opacity: card.isLeftOut ? 0.5 : 1
    }
    Words {
        quiet: true
        text: card.why + (card.isMood ? " " + qsTr("Shown as seven named levels.") : "")
    }
    Flow {
        width: parent.width
        spacing: 12
        Choice {
            width: card.half
            label: qsTr("Treat it as")
            options: card.kinds.map(kind => card.kindNames[kind])
            current: card.kinds.indexOf(card.kind)
            onChosen: index => App.columns.setKind(card.index, card.kinds[index])
        }
        Field {
            visible: !card.isLeftOut
            width: card.half
            label: qsTr("Name")
            text: card.name
            error: card.nameError
            onEdited: text => App.columns.setName(card.index, text)
        }
        Field {
            visible: card.isNumber
            width: card.half
            label: qsTr("Unit (optional)")
            placeholder: qsTr("Such as hours or kg")
            text: card.unit
            onEdited: text => App.columns.setUnit(card.index, text)
        }
        Field {
            id: lowest
            visible: card.isMood
            width: card.half
            label: qsTr("Number that means Very Unpleasant")
            hints: Qt.ImhFormattedNumbersOnly
            onEdited: App.columns.setScale(card.index, lowest.text, highest.text)
            Component.onCompleted: text = card.low
        }
        Field {
            id: highest
            visible: card.isMood
            width: card.half
            label: qsTr("Number that means Very Pleasant")
            hints: Qt.ImhFormattedNumbersOnly
            onEdited: App.columns.setScale(card.index, lowest.text, highest.text)
            Component.onCompleted: text = card.high
        }
        Choice {
            visible: card.isMood || card.isNumber
            width: card.half
            label: qsTr("Several on one day become")
            options: [qsTr("Their average"), qsTr("Their total"), qsTr("The first"), qsTr("The last"),
                qsTr("The highest"), qsTr("The lowest")]
            current: card.combine
            onChosen: index => App.columns.setCombine(card.index, index)
        }
    }
    ErrorText {
        text: card.isMood ? card.scaleError : ""
    }
    PushButton {
        visible: !App.importing // until then, "Leave it out" does the same
        text: qsTr("Delete")
        Accessible.name: qsTr("Delete %1").arg(card.name)
        onClicked: card.deleteAsked()
    }
}
