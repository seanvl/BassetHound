// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Corrects or deletes one entry.
Sheet {
    id: dialog
    title: dialog.sure ? qsTr("Delete this entry?") : qsTr("Correct this entry")

    property int place: -1
    property var entry: ({})
    property var errors: ({})
    property bool sure: false
    readonly property bool isSpan: entry.way === "span" // the second date is its last day

    function openFor(place) {
        dialog.place = place
        entry = App.log.entry(place)
        errors = {}
        sure = false
        date.text = entry.date
        time.text = entry.time
        value.put(entry.value)
        open()
    }

    Words {
        visible: dialog.sure
        text: qsTr("%1 leaves the chart and the results. The app keeps a copy in the project's file, so it is not lost, "
                 + "but it can't be brought back in the app yet.").arg(dialog.entry.shown ?? "")
    }
    Words {
        visible: !dialog.sure && (dialog.entry.lacksLevel ?? false)
        text: qsTr("You logged this as \u201c%1\u201d, without a level. It counts as that in the yes or no view. Pick a level "
                 + "if you want it on mood's own scale too.").arg(dialog.entry.shown ?? "")
    }
    EntryInput {
        id: value
        visible: !dialog.sure && !dialog.isSpan
        width: parent.width
        typedOnly: true
        shows: true
        // Any value can be typed here, also one from before the way of logging changed.
        way: ["yesno", "note", "levels"].includes(dialog.entry.way) ? dialog.entry.way : "number"
        options: dialog.entry.options ?? []
        name: App.log.listed
        yes: dialog.entry.yes ?? ""
        no: dialog.entry.no ?? ""
        unit: dialog.entry.unit ?? ""
        error: dialog.errors.value ?? ""
    }
    Row {
        visible: !dialog.sure
        width: parent.width
        spacing: 12
        Field {
            id: date
            width: (parent.width - 12) / 2
            label: dialog.isSpan ? qsTr("From") : qsTr("Date")
            error: dialog.errors.date ?? ""
        }
        Field {
            id: time
            width: (parent.width - 12) / 2
            label: dialog.isSpan ? qsTr("To") : qsTr("Time")
            placeholder: dialog.isSpan ? qsTr("Still going") : qsTr("The whole day")
            error: dialog.errors.time ?? ""
        }
    }

    footer: [
        PushButton {
            visible: !dialog.sure
            look: "main"
            height: 46
            font.pixelSize: 16
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Save")
            onClicked: {
                dialog.errors = App.log.correct(dialog.place, date.text, time.text, value.value)
                if (Object.keys(dialog.errors).length === 0)
                    dialog.close()
            }
        },
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            text: dialog.sure ? qsTr("Keep it") : qsTr("Cancel")
            onClicked: dialog.sure ? dialog.sure = false : dialog.close()
        },
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            look: dialog.sure ? "plain" : "link"
            text: dialog.sure ? qsTr("Delete it") : qsTr("Delete this entry")
            onClicked: {
                if (!dialog.sure) {
                    dialog.sure = true
                    return
                }
                dialog.close()
                App.log.remove(dialog.place)
            }
        }
    ]
}
