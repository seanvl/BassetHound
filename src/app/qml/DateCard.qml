// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Where the dates come from. Every record needs one, so this comes first and
// looks different from the panels for the data itself.
Card {
    id: card

    readonly property var dates: App.tidy.dateColumns
    readonly property var others: App.tidy.otherColumns
    readonly property bool asksColumn: dates.length > 1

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
        text: qsTr("%1 columns in this file hold dates. Which one says when each record happened?")
            .arg(card.dates.length)
        font.weight: Font.DemiBold
    }
    Words {
        visible: card.asksColumn
        quiet: true
        font.pixelSize: 14
        text: qsTr("These are the first rows of the file. Choose a column by its name.")
    }
    // The first rows, with the date columns in front. A wide file scrolls sideways.
    Flickable {
        visible: card.asksColumn
        width: parent.width
        height: table.height + 10
        contentWidth: table.width
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

        Row {
            id: table
            spacing: 8
            // Counts, not lists, so that a choice doesn't rebuild the table and
            // lose its place.
            Repeater {
                model: card.asksColumn ? card.dates.length : 0
                PreviewColumn {
                    required property int index
                    shown: index < card.dates.length ? card.dates[index] : nothing
                    canChoose: true
                    chosen: App.tidy.dateColumn === index
                    onClicked: App.tidy.dateColumn = index
                }
            }
            Repeater {
                model: card.asksColumn ? card.others.length : 0
                PreviewColumn {
                    required property int index
                    shown: index < card.others.length ? card.others[index] : nothing
                }
            }
        }
    }
    Words {
        visible: text !== ""
        text: App.tidy.dateText
    }

    Words {
        visible: App.tidy.dateOrders.length > 0
        text: qsTr("Every date here could be read two ways. The first one is one of these. Which is right?")
        font.weight: Font.DemiBold
    }
    Flow {
        visible: App.tidy.dateOrders.length > 0
        width: parent.width
        spacing: 10
        Repeater {
            model: App.tidy.dateOrders
            PushButton {
                required property int index
                required property string modelData
                text: modelData
                fill: Theme.back
                chosen: App.tidy.dateOrder === index
                onClicked: App.tidy.dateOrder = index
            }
        }
    }
}
