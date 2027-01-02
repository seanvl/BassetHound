// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// What My data has that this project does not show yet, to use the same data here too.
Card {
    id: card

    readonly property PickList list: App.offerList
    readonly property int count: list.ticked.length

    Item {
        width: parent.width
        height: 44
        Words {
            anchors { left: parent.left; right: all.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
            text: qsTr("My data")
            font { pixelSize: 20; weight: Font.Bold }
        }
        PushButton {
            id: all
            visible: card.list.total > 1
            anchors.right: parent.right
            height: 44
            leftPadding: 14
            text: card.count === card.list.total ? qsTr("Choose none") : qsTr("Choose all")
            onClicked: {
                card.list.tickAll()
                wrong.text = ""
            }
        }
    }
    Words {
        quiet: true
        text: qsTr("You have this already. It stays one and the same: a new entry or a correction counts in every "
                 + "project that uses it.")
    }
    PickFrom {
        width: parent.width
        list: card.list
        onPicked: key => {
            card.list.tick(key)
            wrong.text = ""
        }
    }
    ErrorText { id: wrong }
    PushButton {
        width: Math.min(parent.width, Math.max(320, implicitWidth))
        look: App.hasData ? "plain" : "main"
        enabled: card.count > 0
        text: card.count > 1 ? qsTr("Use these %1 in this project").arg(card.count) : qsTr("Use it in this project")
        onClicked: wrong.text = App.useData(card.list.ticked)
    }
}
