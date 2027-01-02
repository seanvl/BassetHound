// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Asks before data is deleted for good. The user has to type some words first, because it
// can't come back.
Sheet {
    id: ask
    title: qsTr("Delete %1 for good?").arg(ask.data.name ?? "")

    readonly property var data: App.deleting
    readonly property bool asked: data.name !== undefined

    onAskedChanged: {
        if (asked) {
            typed.text = ""
            open()
        } else {
            close()
        }
    }
    onClosed: App.keepData()

    Words {
        text: qsTr("This deletes %1, right away. It can't come back.").arg(ask.data.records ?? "") + " " + (ask.data.used ?? "")
    }
    Words {
        quiet: true
        text: qsTr("The app also deletes it from its own copies. A file you imported, your own backups and Apple "
                 + "Health are not touched.")
    }
    Field {
        id: typed
        width: parent.width
        label: qsTr("To go on, type: %1").arg(ask.data.words ?? "")
        hints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
    }

    footer: [
        PushButton {
            text: qsTr("Keep it")
            width: Math.min(implicitWidth, parent.width)
            chosen: true
            onClicked: ask.close()
        },
        PushButton {
            text: qsTr("Delete this data")
            width: Math.min(implicitWidth, parent.width)
            // It looks at `data` too, so that it follows a new question.
            enabled: ask.asked && App.isRightToDelete(typed.text)
            onClicked: App.deleteData(typed.text)
        }
    ]
}
