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
    required property bool wasMedication // counted, because the user said it is none
    required property bool isSpan

    signal takeOutAsked()
    signal entriesAsked()
    signal countAsked()

    // These are in the order that the app keeps them in.
    readonly property var kindNames: [qsTr("Mood"), qsTr("Number"), qsTr("Yes or no"),
        qsTr("Category"), qsTr("Note"), "", qsTr("Medication")]
    readonly property var combineNames: kind === 2 && !combines.includes(0)
        ? ["", "", qsTr("The first answer"), qsTr("The last answer"), qsTr("Yes if any was yes"), qsTr("Yes only if all were")]
        : [qsTr("Their average"), qsTr("Their total"), qsTr("The first"), qsTr("The last"), qsTr("The highest"), qsTr("The lowest")]
    readonly property bool isMood: kind === 0
    readonly property bool isNumber: kind === 1
    // A health app keeps moods as numbers from -1 to 1, which say little to a person.
    readonly property bool isPlain: !App.tidy.importing && low === "-1" && high === "1"
    readonly property bool isLeftOut: kind === 5
    readonly property bool isMedication: kind === 6
    // It goes into that data set, which already has a name and a kind.
    readonly property bool isJoined: join !== 1 && !isLeftOut
    readonly property bool isSettled: wasMedication || isSpan // how it is read
    readonly property real half: width < 560 ? width - 40 : (width - 52) / 2

    Item {
        width: parent.width
        height: Math.max(title.height, leave.height)
        Words {
            id: title
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - leave.width - 12
            text: card.isJoined ? card.match.name : card.name === "" ? qsTr("(no name)") : card.name
            font { pixelSize: 21; weight: Font.ExtraBold }
            opacity: card.isLeftOut ? 0.5 : 1
        }
        PushButton {
            id: leave
            // An import keeps all of a file. What isn't on the chart waits in the list of what can be.
            visible: !App.tidy.importing || card.isLeftOut
            anchors.right: parent.right
            text: card.isLeftOut ? qsTr("Bring it back") : qsTr("Leave it out")
            Accessible.name: (card.isLeftOut ? qsTr("Bring back %1") : qsTr("Leave out %1")).arg(card.name)
            onClicked: App.tidy.columns.setLeftOut(card.index, !card.isLeftOut)
        }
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
            : card.isSpan ? qsTr("Spans of dates. Every day in one counts as a yes.")
            : card.wasMedication ? qsTr("Counted by the day. It came in as a medication.")
            : card.why + (card.isMood ? " " + qsTr("Shown as seven named levels.") : "")
    }
    Flow {
        visible: !card.isLeftOut && !card.isJoined && card.about === ""
        width: parent.width
        spacing: 12
        Choice {
            visible: !card.isSettled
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
            visible: card.isNumber && !card.isSettled
            width: card.half
            label: qsTr("Unit (optional)")
            placeholder: qsTr("Such as hours or kg")
            text: card.unit
            onEdited: text => App.tidy.columns.setUnit(card.index, text)
        }
        Field {
            id: lowest
            visible: card.isMood && !card.isPlain
            width: card.half
            label: qsTr("Number that means Very Unpleasant")
            hints: Qt.ImhFormattedNumbersOnly
            onEdited: App.tidy.columns.setScale(card.index, lowest.text, highest.text)
            Component.onCompleted: text = card.low
        }
        Field {
            id: highest
            visible: card.isMood && !card.isPlain
            width: card.half
            label: qsTr("Number that means Very Pleasant")
            hints: Qt.ImhFormattedNumbersOnly
            onEdited: App.tidy.columns.setScale(card.index, lowest.text, highest.text)
            Component.onCompleted: text = card.high
        }
        Choice {
            visible: !card.isSettled && (card.isMood || card.isNumber || card.kind === 2)
            width: card.half
            label: qsTr("Several on one day become")
            options: card.combines.map(way => card.combineNames[way])
            current: card.combines.indexOf(card.combine)
            onChosen: index => App.tidy.columns.setCombine(card.index, card.combines[index])
        }
    }
    Column {
        visible: !App.tidy.importing && (card.isMood || card.isNumber)
        width: parent.width
        spacing: 8
        Words { text: qsTr("Show it as") }
        Flow {
            width: parent.width
            spacing: 8
            PushButton {
                text: card.isMood ? qsTr("Its own scale") : qsTr("Its numbers")
                chosen: !card.asYesNo
                onClicked: App.tidy.columns.setAsYesNo(card.index, false)
            }
            PushButton {
                text: card.isMood ? qsTr("Good or rough days") : qsTr("Yes or no")
                chosen: card.asYesNo
                onClicked: App.tidy.columns.setAsYesNo(card.index, true)
            }
        }
        Words {
            quiet: true
            font.pixelSize: 14
            text: qsTr("This only changes what you see first. Your entries stay as they are, and the chart can "
                     + "always switch between the two.")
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
        current: card.byDose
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
    // What My data says about it, once it is saved.
    readonly property var held: App.tidy.importing ? undefined : App.myData.items.find(item => item.key === key)
    Words {
        visible: Boolean(card.held) && card.held.others !== ""
        quiet: true
        text: !card.held ? "" : qsTr("%1 uses it too. Its name, unit, kind and entries are the same there.").arg(card.held.others)
    }
    Tick {
        visible: Boolean(card.held) && card.held.others === ""
        text: qsTr("Only this project may use it")
        checked: Boolean(card.held) && card.held.onlyIn !== ""
        onToggled: App.setOnlyHere(card.key, checked)
    }
    Flow {
        visible: !App.tidy.importing // until then, leaving it out is enough
        width: parent.width
        spacing: 10
        PushButton {
            text: qsTr("See entries")
            Accessible.name: qsTr("See the entries of %1").arg(card.name)
            onClicked: card.entriesAsked()
        }
        PushButton {
            visible: card.isMedication
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("This isn't a medication")
            onClicked: card.countAsked()
        }
        PushButton {
            visible: card.wasMedication && !card.isLeftOut
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Make it a medication again")
            onClicked: App.makeMedication(card.key)
        }
        PushButton {
            text: qsTr("Take it out")
            Accessible.name: qsTr("Take %1 out of this project").arg(card.name)
            onClicked: card.takeOutAsked()
        }
        PushButton {
            text: qsTr("Delete for good")
            Accessible.name: qsTr("Delete %1 for good").arg(card.name)
            onClicked: App.askToDelete(card.key)
        }
    }
}
