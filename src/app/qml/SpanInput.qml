// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The first and the last day of something that takes a while, such as a trip.
Column {
    id: span

    property string key: "" // of the thing, or empty for something new
    property string openSince: "" // when the last one began, if it is still going
    signal done()

    spacing: 14

    Card {
        visible: span.key === ""
        Field {
            id: name
            width: parent.width
            label: qsTr("What is it?")
            placeholder: qsTr("Such as Trip, Cold or New project")
            error: App.log.newNameError
        }
    }
    Words {
        visible: span.openSince !== ""
        text: qsTr("It is going on since %1.").arg(span.openSince)
        font.weight: Font.Bold
    }
    Rectangle {
        width: parent.width
        height: dates.height + 32
        radius: 20
        color: Theme.dateFill
        border { width: 1.5; color: Theme.dateLine }
        Column {
            id: dates
            x: 18
            y: 16
            width: parent.width - 36
            spacing: 12
            Row {
                width: parent.width
                spacing: 12
                Field {
                    id: first
                    visible: span.openSince === ""
                    width: (parent.width - 12) / 2
                    label: qsTr("From")
                    error: App.log.spanErrors.first ?? ""
                    Component.onCompleted: text = App.log.date
                }
                Field {
                    id: last
                    visible: !going.checked || span.openSince !== ""
                    width: (parent.width - 12) / 2
                    label: span.openSince !== "" ? qsTr("Last day") : qsTr("To")
                    error: App.log.spanErrors.last ?? ""
                    Component.onCompleted: text = App.log.date
                }
            }
            Tick {
                id: going
                visible: span.openSince === ""
                text: qsTr("Still going")
            }
        }
    }
    Words {
        visible: span.openSince === ""
        quiet: true
        text: qsTr("Every day from the first to the last counts as a yes, and all other days as a no. So you can compare them.")
    }
    PushButton {
        look: "main"
        text: span.openSince !== "" ? qsTr("It ended") : qsTr("Save")
        onClicked: {
            if (App.log.logSpan(span.key, name.text, first.text, going.checked && span.openSince === "" ? "" : last.text))
                span.done()
        }
    }
}
