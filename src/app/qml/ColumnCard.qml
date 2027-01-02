// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One column: what the app thinks it is, and the choices that go with that.
Column {
    id: card

    width: parent.width

    property bool opensFirst: false // when there are only a few

    required property int index
    required property string name
    required property string unit
    required property int kind
    required property int combine
    required property int several // times in the file with more than one value
    required property var combines // the ways that make sense for it
    required property string low
    required property string high
    required property string why
    required property var kinds
    required property string nameError
    required property string scaleError
    required property string key
    required property var match // the data set in the project that this goes with, if any
    required property int join
    required property string about // what the health app gave, if it came from there
    required property bool aboutMood
    required property var doses // what there is to know about a medication
    required property int byDose
    required property int unmarked
    required property bool asYesNo // how it is shown, which changes nothing about its records

    // These are in the order that the app keeps them in.
    readonly property var kindNames: [qsTr("Mood"), qsTr("Number"), qsTr("Yes or no"),
        qsTr("Category"), qsTr("Note"), "", qsTr("Medication")]
    readonly property var combineNames: kind === 2 && !combines.includes(0)
        ? ["", "", qsTr("The first answer"), qsTr("The last answer"), qsTr("Yes if any was yes"), qsTr("Yes only if all were")]
        : [qsTr("Their average"), qsTr("Their total"), qsTr("The first"), qsTr("The last"), qsTr("The highest"), qsTr("The lowest")]
    readonly property bool isMood: kind === 0
    readonly property bool isNumber: kind === 1
    readonly property bool isLeftOut: kind === 5
    readonly property bool isMedication: kind === 6
    // It goes into that data set, which already has a name and a kind.
    readonly property bool isJoined: join !== 1 && !isLeftOut
    // What needs an answer or a correction is always open. Else as the user wants it: 1 or 0.
    property int wanted: -1
    readonly property bool isAsking: nameError !== "" || (isMood && scaleError !== "") || (join === 0 && !isLeftOut)
    readonly property bool isOpen: isAsking || (wanted < 0 ? opensFirst : wanted === 1)
    // It stays open while the user answers.
    onIsAskingChanged: if (isAsking) wanted = 1
    Component.onCompleted: if (isAsking) wanted = 1

    readonly property string title: isJoined ? match.name : name === "" ? qsTr("(no name)") : name
    readonly property string brief: isLeftOut ? qsTr("Left out")
        : isJoined ? match.title ?? ""
        : about !== "" ? about
        : [kindNames[kind], isNumber ? unit : "", isNumber && several > 0 ? qsTr("several on one day: %1").arg(combineNames[combine].toLowerCase()) : ""]
            .filter(part => part !== "").join(" \u00b7 ")

    readonly property real half: width < 560 ? width - 40 : (width - 52) / 2

    ManageRow {
        width: parent.width
        text: card.title
        about: card.brief
        group: card.key
        fold: card.isOpen ? "open" : "closed"
        opacity: card.isLeftOut ? 0.6 : 1
        onClicked: card.wanted = card.isOpen ? 0 : 1
        Rectangle { width: parent.width; height: 1; color: Theme.line; visible: card.index > 0 }
    }
    Card {
        visible: card.isOpen
        PushButton {
            // An import keeps all of a file. What isn't on the chart waits in the list of what can be.
            visible: card.isLeftOut
            text: qsTr("Bring it back")
            Accessible.name: qsTr("Bring back %1").arg(card.name)
            onClicked: App.tidy.columns.setLeftOut(card.index, false)
        }
        Words {
            visible: card.match.title !== undefined && !card.isLeftOut
            text: card.match.title ?? ""
            font.weight: Font.Bold
        }
        Words {
            visible: card.match.title !== undefined && !card.isLeftOut
            text: card.match.text ?? ""
        }
        Flow {
            visible: (card.match.options ?? []).length > 0 && !card.isLeftOut
            width: parent.width
            spacing: 10
            Repeater {
                model: card.match.options ?? []
                PushButton {
                    required property var modelData
                    width: Math.min(implicitWidth, parent.width)
                    text: modelData.text
                    chosen: card.join === modelData.join
                    onClicked: App.tidy.columns.setJoin(card.index, modelData.join)
                }
            }
        }
        Words {
            visible: !card.isJoined && card.about !== ""
            quiet: true
            text: card.isLeftOut ? qsTr("Left out.") + " " + card.about : card.about
        }
        Choice {
            visible: card.about !== "" && card.aboutMood && !card.isLeftOut && !card.isJoined
            width: card.half
            label: qsTr("Show it as")
            options: [qsTr("Good or rough days"), qsTr("Seven levels")]
            current: card.asYesNo ? 0 : 1
            onChosen: index => App.tidy.columns.setAsYesNo(card.index, index === 0)
        }
        Words {
            visible: card.about !== "" && card.aboutMood && !card.isLeftOut && !card.isJoined
            quiet: true
            text: (card.asYesNo ? qsTr("Anything above Neutral counts as good.")
                                : qsTr("From Very Unpleasant to Very Pleasant."))
                + " " + qsTr("The exact moods are kept, and you can change this later.")
        }
        Words {
            visible: !card.isJoined && card.about === ""
            quiet: true
            text: card.isLeftOut ? qsTr("Left out.") + " " + card.why
                : card.why + (card.isMood ? " " + qsTr("Shown as seven named levels.") : "")
        }
        Flow {
            visible: !card.isLeftOut && !card.isJoined && card.about === ""
            width: parent.width
            spacing: 12
            Choice {
                width: card.half
                label: qsTr("Treat it as")
                options: card.kinds.map(kind => card.kindNames[kind])
                current: card.kinds.indexOf(card.kind)
                onChosen: index => App.tidy.columns.setKind(card.index, card.kinds[index])
            }
            Field {
                width: card.half
                label: qsTr("Name")
                text: card.name
                error: card.nameError
                onEdited: text => App.tidy.columns.setName(card.index, text)
            }
            Field {
                visible: card.isNumber
                width: card.half
                label: qsTr("Unit (optional)")
                placeholder: qsTr("Such as hours or kg")
                text: card.unit
                onEdited: text => App.tidy.columns.setUnit(card.index, text)
            }
            Field {
                id: lowest
                visible: card.isMood
                width: card.half
                label: qsTr("Number that means Very Unpleasant")
                hints: Qt.ImhFormattedNumbersOnly
                onEdited: App.tidy.columns.setScale(card.index, lowest.text, highest.text)
                Component.onCompleted: text = card.low
            }
            Field {
                id: highest
                visible: card.isMood
                width: card.half
                label: qsTr("Number that means Very Pleasant")
                hints: Qt.ImhFormattedNumbersOnly
                onEdited: App.tidy.columns.setScale(card.index, lowest.text, highest.text)
                Component.onCompleted: text = card.high
            }
            Choice {
                visible: (card.isMood || card.isNumber || card.kind === 2)
                width: card.half
                label: qsTr("Several on one day become")
                options: card.combines.map(way => card.combineNames[way])
                current: card.combines.indexOf(card.combine)
                onChosen: index => App.tidy.columns.setCombine(card.index, card.combines[index])
            }
        }
        Words {
            visible: card.several > 0 && card.isNumber && !card.isJoined && card.about === ""
            text: (card.several === 1 ? qsTr("One date or time in this file has more than one value.")
                                      : qsTr("%1 dates or times in this file have more than one value.").arg(card.several))
                + " " + (card.combine === 1 ? qsTr("They are added up.")
                                            : qsTr("If they are amounts that add up, choose their total."))
        }
        Words {
            visible: card.isMedication && !card.isJoined && text !== ""
            text: [card.doses.text ?? ""].concat(card.doses.spans ?? []).join("\n")
        }
        DoseChoice {
            visible: card.isMedication && !card.isJoined && (card.doses.count ?? 0) > 1
            width: parent.width
            name: card.name
            byDose: card.byDose
            onChosen: byDose => App.tidy.columns.setByDose(card.index, byDose)
        }
        Choice {
            visible: card.isMedication && !card.isJoined && (card.doses.unmarked ?? 0) > 0
            width: card.half
            label: card.doses.unmarked === 1 ? qsTr("1 day has no record. What was it?")
                                             : qsTr("%1 days have no record. What were they?").arg(card.doses.unmarked)
            options: [qsTr("I don't know"), qsTr("Taken"), qsTr("Skipped")]
            current: card.unmarked
            onChosen: index => App.tidy.columns.setUnmarked(card.index, index)
        }
        ErrorText {
            text: card.isMood && !card.isJoined ? card.scaleError : ""
        }
    }
    Item { visible: card.isOpen; width: 1; height: 12 }
}
