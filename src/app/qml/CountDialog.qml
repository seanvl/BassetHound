// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Turns a medication into something that is counted.
Sheet {
    id: dialog
    title: qsTr("Not a medication")

    property string key
    property string source
    property var there: ({}) // what is logged under that name already
    property int together: -1 // 1 to join it, 0 to keep them apart
    property string error: ""

    function openFor(key, name) {
        dialog.key = key
        field.text = name
        look()
        open()
    }
    function look() {
        there = App.sameName(key, field.text)
        together = -1
        error = ""
    }

    Field {
        id: field
        width: parent.width
        label: qsTr("Call it")
        error: dialog.error
        onEdited: dialog.look()
    }
    Words {
        text: qsTr("Each dose you marked as taken counts as one time. Skipped doses count as none.")
    }
    Words {
        visible: dialog.there.text !== undefined
        text: dialog.there.text ?? ""
        font.weight: Font.Bold
    }
    Flow {
        visible: dialog.there.text !== undefined
        width: parent.width
        spacing: 10
        Repeater {
            model: [[1, qsTr("Yes, one history")], [0, qsTr("No, keep them apart")]]
            PushButton {
                required property var modelData
                width: Math.min(implicitWidth, parent.width)
                text: modelData[1]
                chosen: dialog.together === modelData[0]
                onClicked: {
                    dialog.together = modelData[0]
                    dialog.error = ""
                }
            }
        }
    }
    Words {
        quiet: true
        text: dialog.together === 1
            ? qsTr("The records stay as they are, and you can make it a medication again. What you logged here then stays with it.")
            : qsTr("The records stay as they are, and you can make it a medication again at any time.")
    }

    footer: [
        PushButton {
            look: "main"
            height: 46
            font.pixelSize: 16
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Save")
            onClicked: {
                dialog.error = App.countDoses(dialog.key, field.text, dialog.together)
                if (dialog.error === "")
                    dialog.close()
            }
        },
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Cancel")
            onClicked: dialog.close()
        }
    ]
}
