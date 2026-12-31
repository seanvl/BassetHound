// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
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
    signal given(string value)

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
    Flow {
        visible: entry.way === "levels" || entry.way === "scale" || entry.way === "words"
        width: parent.width
        spacing: 8
        Repeater {
            model: entry.way === "levels" ? entry.options.slice().reverse() : entry.options
            PushButton {
                required property string modelData
                // Levels are in order, so they go below one another.
                width: entry.way === "levels" ? entry.width : Math.min(entry.way === "scale" ? 50 : implicitWidth, entry.width)
                leftPadding: entry.way === "scale" ? 4 : 14
                text: modelData
                chosen: entry.shows && entry.value === modelData
                Accessible.name: qsTr("%1: %2").arg(entry.name).arg(modelData)
                onClicked: entry.give(modelData)
            }
        }
    }
    Words {
        visible: entry.way === "scale" && entry.options.length > 0
        quiet: true
        font.pixelSize: 14
        text: qsTr("%1 is the least and %2 the most.").arg(entry.options[0] ?? "").arg(entry.options[entry.options.length - 1] ?? "")
    }
    Field {
        id: field
        visible: entry.way === "number" || entry.way === "words"
        width: Math.min(320, parent.width)
        label: entry.way === "words" ? qsTr("Something else")
            : entry.unit !== "" ? qsTr("In %1").arg(entry.unit) : qsTr("Number")
        hints: entry.way === "number" ? Qt.ImhFormattedNumbersOnly : Qt.ImhNone
        input.Accessible.name: entry.name + ", " + label
        onEdited: text => entry.value = text
        onAccepted: if (!entry.typedOnly) entry.give(text)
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
        visible: !entry.typedOnly && (entry.way === "number" || entry.way === "note" || entry.way === "words")
        text: entry.action
        Accessible.name: entry.action + ", " + entry.name
        onClicked: entry.give(entry.typed)
    }
}
