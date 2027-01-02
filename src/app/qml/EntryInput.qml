// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Takes one value: a tap for anything with a few answers, and a box for the rest.
Column {
    id: entry

    property string way: "yesno"
    property string yes: qsTr("Yes")
    property string no: qsTr("No")
    property var options: []
    property string unit: ""
    property string name: ""
    property string action: qsTr("Save")
    property string error: ""
    property bool typedOnly: false // no button, for a dialog that has its own
    property string value: "" // what is chosen or typed
    property bool shows: false // whether to show which answer is chosen
    property bool isShort: false // only what takes one tap, and a button for the rest
    property int usual: 0 // how many options come first, if there are too many for buttons
    property color fill: Theme.soft // of the buttons
    signal given(string value)
    signal moreWanted() // than the short one has

    readonly property bool isWide: width >= 620
    readonly property int columns: way === "levels" ? (isWide ? 7 : 4) : way === "words" ? (isWide ? 4 : 2)
        : isWide ? Math.min(10, Math.max(5, options.length)) : options.length > 10 && options.length < 13 ? 6 : 5
    readonly property var onButtons: way !== "words" ? options : usual > 0 ? options.slice(0, usual) : options

    // From blue over gray to orange, as on the chart.
    function levelColor(index) {
        const from = index < 3 ? Theme.down : Theme.up
        const part = Math.abs(index - 3) / 3
        return Qt.rgba(Theme.off.r + (from.r - Theme.off.r) * part, Theme.off.g + (from.g - Theme.off.g) * part,
                       Theme.off.b + (from.b - Theme.off.b) * part, 1)
    }

    readonly property string typed: way === "note" ? note.text : field.text

    function put(text) {
        value = text
        field.text = text
        note.text = text
    }
    function give(text) {
        value = text
        given(text)
    }

    spacing: 10

    Row {
        visible: entry.way === "yesno"
        width: parent.width
        spacing: 10
        Repeater {
            model: [["yes", entry.yes], ["no", entry.no]]
            PushButton {
                required property var modelData
                width: Math.min(200, (entry.width - 10) / 2)
                height: 54
                text: modelData[1]
                chosen: entry.shows && entry.value === modelData[0]
                Accessible.name: qsTr("%1: %2").arg(entry.name).arg(modelData[1])
                onClicked: entry.give(modelData[0])
            }
        }
    }
    PushButton {
        visible: entry.way === "count"
        width: Math.min(200, entry.width)
        height: 54
        text: qsTr("Add one")
        Accessible.name: qsTr("%1: add one").arg(entry.name)
        onClicked: entry.give("1")
    }
    Grid {
        id: answers
        visible: entry.way === "levels" || entry.way === "scale" || (entry.way === "words" && entry.options.length > 0)
        width: parent.width
        columns: entry.columns
        spacing: 6
        Repeater {
            model: answers.visible ? entry.onButtons : []
            AbstractButton {
                id: answer
                required property int index
                required property string modelData
                readonly property bool isChosen: entry.shows && entry.value === modelData
                width: (answers.width - (answers.columns - 1) * answers.spacing) / answers.columns
                height: entry.way === "levels" ? (entry.isWide ? 88 : 72) : 52
                text: modelData
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("%1: %2").arg(entry.name).arg(modelData)
                Accessible.checked: isChosen
                Accessible.onPressAction: clicked()
                onClicked: entry.give(modelData)
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                background: Rectangle {
                    radius: 12
                    color: answer.isChosen ? Theme.ink : answer.hovered || answer.pressed ? Theme.line : entry.fill
                    border { width: answer.visualFocus ? 3 : 0; color: Theme.focus }
                }
                contentItem: Item {
                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 2
                        spacing: 4
                        Rectangle {
                            visible: entry.way === "levels"
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 18
                            height: 18
                            radius: 9
                            color: entry.levelColor(answer.index)
                        }
                        Text {
                            width: parent.width
                            text: answer.text
                            color: answer.isChosen ? Theme.back : Theme.ink
                            font { pixelSize: entry.way === "levels" ? (answers.width < 300 ? 11 : answers.width < 330 ? 12 : 14) : 16; weight: Font.DemiBold }
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: entry.way === "levels" ? Text.WordWrap : Text.NoWrap
                            elide: Text.ElideRight
                            maximumLineCount: 2
                            textFormat: Text.PlainText
                        }
                    }
                }
            }
        }
        PushButton {
            visible: entry.way === "words" && (entry.usual > 0 || entry.isShort)
            width: (answers.width - (answers.columns - 1) * answers.spacing) / answers.columns
            height: 52
            leftPadding: 8
            text: entry.usual > 0 ? qsTr("All %1\u2026").arg(entry.options.length) : qsTr("Other\u2026")
            Accessible.name: qsTr("%1: %2").arg(entry.name).arg(text)
            onClicked: entry.usual > 0 ? all.open() : entry.moreWanted()
        }
    }
    ChoiceSheet {
        id: all
        heading: entry.name
        options: entry.options
        usual: entry.usual
        onChosen: value => entry.give(value)
    }
    Words {
        visible: entry.way === "scale" && !entry.isShort && entry.options.length > 0
        quiet: true
        font.pixelSize: 14
        text: qsTr("%1 is the least and %2 the most.").arg(entry.options[0] ?? "").arg(entry.options[entry.options.length - 1] ?? "")
    }
    Row {
        visible: entry.way === "number" || (entry.way === "words" && !entry.isShort)
        width: parent.width
        spacing: 8
        Field {
            id: field
            width: Math.min(320, parent.width - (log.visible ? log.width + 8 : 0))
            label: entry.way === "words" ? qsTr("Something else")
                : entry.unit !== "" ? qsTr("In %1").arg(entry.unit) : qsTr("Number")
            hints: entry.way === "number" ? Qt.ImhFormattedNumbersOnly : Qt.ImhNone
            input.Accessible.name: entry.name + ", " + label
            onEdited: text => entry.value = text
            onAccepted: if (!entry.typedOnly) entry.give(text)
        }
        PushButton {
            id: log
            visible: !entry.typedOnly
            y: field.input.y
            text: entry.action
            Accessible.name: entry.action + ", " + entry.name
            onClicked: entry.give(entry.typed)
        }
    }
    LongField {
        id: note
        visible: entry.way === "note"
        width: parent.width
        label: qsTr("Note")
        onTextChanged: entry.value = text
    }
    ErrorText { text: entry.error }
    PushButton {
        visible: !entry.typedOnly && entry.way === "note"
        text: entry.action
        Accessible.name: entry.action + ", " + entry.name
        onClicked: entry.give(entry.typed)
    }
}
