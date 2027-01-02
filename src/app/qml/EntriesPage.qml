// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Everything recorded in one data set, newest first, to correct or delete.
Item {
    id: page

    property real bottomEdge: 0
    readonly property bool isNarrow: width < 700
    readonly property real margin: isNarrow ? 16 : 24
    readonly property real wide: Math.min(1340, width - 2 * margin)
    readonly property real edge: (width - wide) / 2
    readonly property int columns: wide >= 900 ? 2 : 1
    readonly property real between: 40

    Binding {
        target: App.entryList
        property: "columns"
        value: page.columns
    }
    FontMetrics {
        id: timeFont
        font.pixelSize: 15
    }

    Item {
        id: header
        x: page.edge
        y: page.isNarrow ? 12 : 20
        width: page.wide
        height: 44
        PushButton {
            id: backButton
            look: "link"
            underlined: false
            height: 44
            width: page.isNarrow ? 32 : implicitWidth
            font.pixelSize: page.isNarrow ? 26 : 16
            text: page.isNarrow ? "\u2039" : "\u2039 " + qsTr("Manage data")
            Accessible.name: qsTr("Back to managing data")
            onClicked: App.backToData()
        }
        Title {
            id: title
            anchors { left: backButton.right; leftMargin: page.isNarrow ? 0 : 14; verticalCenter: parent.verticalCenter }
            width: Math.min(implicitWidth, buttons.x - x - 8)
            text: App.log.listed
            font.pixelSize: page.isNarrow ? 24 : 26
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Words {
            visible: !page.isNarrow
            anchors { left: title.right; leftMargin: 16; right: buttons.left; rightMargin: 12; baseline: title.baseline }
            quiet: true
            text: App.entryList.about
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            font.pixelSize: 15
        }
        Row {
            id: buttons
            anchors.right: parent.right
            spacing: 8
            PushButton {
                visible: App.entryList.total > 20
                height: 44
                leftPadding: 14
                text: (page.isNarrow ? qsTr("Go to") : qsTr("Go to a date")) + " \u25be"
                Accessible.name: qsTr("Go to a date")
                onClicked: goTo.open()
            }
            PushButton {
                height: 44
                leftPadding: 14
                look: "main"
                text: "+ " + qsTr("Add")
                Accessible.name: qsTr("Add an entry")
                onClicked: App.logInto(App.log.listedKey)
            }
        }
    }

    Words {
        visible: App.entryList.total === 0
        anchors { top: header.bottom; topMargin: 20 }
        x: page.edge
        width: page.wide
        quiet: true
        text: qsTr("There is nothing here yet.")
    }

    ListView {
        id: list
        anchors { top: header.bottom; topMargin: 12; bottom: parent.bottom }
        x: page.edge - 8 // room for what is pointed at
        width: page.wide + 8
        bottomMargin: page.bottomEdge + 16
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollBar {}
        // There can be thousands, so only what is in sight is made.
        model: App.entryList
        delegate: Item {
            id: row
            required property var model
            readonly property bool isHeading: model.group !== ""
            width: list.width
            height: isHeading ? heading.height : entries.height
            ManageRow {
                id: heading
                visible: row.isHeading
                x: 8
                width: page.wide
                text: row.model.name
                count: row.model.count
                level: row.model.level
                group: row.model.group
                fold: row.model.fold
                onClicked: App.entryList.toggle(row.model.group)
            }
            Row {
                id: entries
                readonly property real inset: row.model.level * 14
                visible: !row.isHeading
                x: 8 + inset
                spacing: page.between
                Repeater {
                    model: row.isHeading ? 0 : Math.round(row.model.cells.length / EntryList.CellCount)
                    EntryRow {
                        required property int index
                        width: (page.wide - entries.inset - (page.columns - 1) * page.between) / page.columns
                        // Wide enough for the time as it is written here.
                        timeWidth: Math.ceil(timeFont.advanceWidth(new Date(2000, 0, 1, 22, 58).toLocaleTimeString(Qt.locale(), Locale.ShortFormat))) + 14
                        cells: row.model.cells.slice(index * EntryList.CellCount, (index + 1) * EntryList.CellCount)
                        onPicked: place => dialog.openFor(place)
                    }
                }
            }
        }
    }

    EntryDialog { id: dialog }
    GoToSheet {
        id: goTo
        onChosen: (year, month) => {
            const place = App.entryList.goTo(year, month)
            if (place >= 0)
                list.positionViewAtIndex(place, ListView.Beginning)
        }
    }
}
