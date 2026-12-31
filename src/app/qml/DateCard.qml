// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Where the dates come from. Every record needs one, so this comes first and
// looks different from the panels for the data itself.
Card {
    id: card

    readonly property bool asksColumn: App.dateColumns.length > 1

    color: Theme.dateFill
    border { width: 2; color: Theme.dateLine }

    Row {
        width: parent.width
        spacing: 12
        // A small calendar page.
        Rectangle {
            id: calendar
            width: 28
            height: 28
            radius: 6
            color: Theme.back
            border { width: 2; color: Theme.dateLine }
            Rectangle {
                width: parent.width
                height: 9
                radius: 4
                color: Theme.dateLine
            }
            Rectangle {
                x: 9
                y: 14
                width: 10
                height: 7
                radius: 2
                color: Theme.dateLine
            }
        }
        Words {
            width: parent.width - calendar.width - parent.spacing
            text: qsTr("When it happened")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
    }

    Words {
        visible: card.asksColumn
        text: qsTr("This file has %1 columns with dates. Which one says when each record happened?")
            .arg(App.dateColumns.length)
        font.weight: Font.DemiBold
    }
    Flow {
        visible: card.asksColumn
        width: parent.width
        spacing: 10
        Repeater {
            model: App.dateColumns
            PushButton {
                required property int index
                required property var modelData
                width: Math.min(implicitWidth, parent.width)
                text: modelData.name
                hint: modelData.example
                fill: Theme.back
                chosen: App.dateColumn === index
                onClicked: App.dateColumn = index
            }
        }
    }
    Words {
        visible: text !== ""
        text: App.dateText
    }

    Words {
        visible: App.dateOrders.length > 0
        text: qsTr("Every date here could be read two ways. The first one is one of these. Which is right?")
        font.weight: Font.DemiBold
    }
    Flow {
        visible: App.dateOrders.length > 0
        width: parent.width
        spacing: 10
        Repeater {
            model: App.dateOrders
            PushButton {
                required property int index
                required property string modelData
                text: modelData
                fill: Theme.back
                chosen: App.dateOrder === index
                onClicked: App.dateOrder = index
            }
        }
    }
}
