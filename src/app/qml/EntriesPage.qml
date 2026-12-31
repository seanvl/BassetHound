// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Everything recorded in one data set, to correct or delete.
Page {
    id: page

    PushButton {
        look: "link"
        text: "\u2039 " + qsTr("Manage data")
        Accessible.name: qsTr("Back to managing data")
        onClicked: App.backToData()
    }
    Title { text: App.log.listed }
    PushButton {
        look: "main"
        text: qsTr("Add an entry")
        onClicked: App.logInto(App.log.listedKey)
    }
    Words {
        quiet: true
        text: App.log.entries.length === 0 ? qsTr("There is nothing here yet.")
                                           : qsTr("Newest first. Tap an entry to correct or delete it.")
    }
    Column {
        width: parent.width
        Repeater {
            model: App.log.entries
            PushButton {
                id: row
                required property var modelData
                width: parent.width
                look: "link"
                underlined: false
                ink: Theme.ink
                hint: modelData.from === "" ? modelData.when : modelData.when + "  \u00b7  " + modelData.from
                text: modelData.value
                Accessible.name: modelData.value + ", " + modelData.when + ", " + modelData.from
                onClicked: dialog.openFor(modelData.place)
                Rectangle { width: parent.width; height: 1; color: Theme.line }
            }
        }
    }
    PushButton {
        visible: App.log.moreEntries > 0
        text: qsTr("Show more (%1 left)").arg(App.log.moreEntries)
        onClicked: App.log.showMore()
    }

    EntryDialog { id: dialog }
}
