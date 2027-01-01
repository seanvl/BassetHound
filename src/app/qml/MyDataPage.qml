// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Everything the user has, whatever project uses it.
Page {
    id: page

    PushButton {
        look: "link"
        text: "\u2039 " + qsTr("Projects")
        onClicked: App.showProjects()
    }
    Title { text: qsTr("My data") }
    Words {
        quiet: true
        text: App.myData.items.length === 0
            ? qsTr("There is nothing here yet. What you import or log in a project shows up here, and other projects can use it too.")
            : qsTr("Everything you imported or logged is here once, and any project can use it. A new entry or a "
                 + "correction counts in all of them.")
    }
    Repeater {
        model: App.myData.items
        Card {
            id: card
            required property var modelData
            Words {
                text: card.modelData.name === "" ? qsTr("(no name)") : card.modelData.name
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                quiet: true
                text: card.modelData.about
            }
            Words { text: card.modelData.used }
            Words {
                visible: card.modelData.onlyIn !== ""
                text: qsTr("Only %1 may use it.").arg(card.modelData.onlyIn)
            }
            Flow {
                width: parent.width
                spacing: 10
                PushButton {
                    visible: card.modelData.onlyIn !== ""
                    text: qsTr("Let every project use it")
                    onClicked: App.shareWithAll(card.modelData.key)
                }
                PushButton {
                    visible: card.modelData.deleted
                    text: qsTr("Bring it back")
                    onClicked: App.bringBackMemory(card.modelData.key)
                }
                PushButton {
                    text: qsTr("Delete for good")
                    Accessible.name: qsTr("Delete %1 for good").arg(card.modelData.name)
                    onClicked: App.askToDelete(card.modelData.key)
                }
            }
        }
    }
}
