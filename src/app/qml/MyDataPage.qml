// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Everything the user has, whatever project uses it: a table, or on a narrow screen a list.
Item {
    id: page

    property real bottomEdge: 0
    readonly property bool isNarrow: width < 700
    readonly property bool isEmpty: App.myDataList.total === 0
    readonly property bool isLong: App.myDataList.total > 8
    readonly property real margin: isNarrow ? 16 : 24
    readonly property real wide: Math.min(1340, width - 2 * margin)
    readonly property real edge: (width - wide) / 2
    readonly property var orders: [{key: "entries", text: qsTr("Most entries")}, {key: "name", text: qsTr("By name")},
        {key: "latest", text: qsTr("Latest entry")}]
    // What the table shows after the name, from the row's cells.
    readonly property var columns: [{title: qsTr("From"), share: 0.23}, {title: qsTr("Entries"), share: 0.165, isNumber: true},
        {title: qsTr("First to last"), share: 0.395}, {title: qsTr("Used in"), share: 0.21}]
    readonly property real tableWidth: wide * (wide < 900 ? 0.66 : 0.58)

    component Cells: Row {
        id: cells
        property var texts: []
        width: page.tableWidth - 30
        Repeater {
            model: page.columns
            Words {
                required property int index
                required property var modelData
                width: cells.width * modelData.share
                rightPadding: modelData.isNumber ? 18 : 10
                horizontalAlignment: modelData.isNumber ? Text.AlignRight : Text.AlignLeft
                quiet: true
                text: cells.texts[index] ?? ""
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.pixelSize: 15
            }
        }
    }

    component Find: Search {
        placeholderText: qsTr("Find one of %1").arg(App.myDataList.total)
        text: App.myDataList.search
        onTextEdited: App.myDataList.search = text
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
            text: page.isNarrow ? "\u2039" : "\u2039 " + qsTr("Projects")
            Accessible.name: qsTr("Back to projects")
            onClicked: App.showProjects()
        }
        Title {
            anchors { left: backButton.right; leftMargin: page.isNarrow ? 0 : 14; right: buttons.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            text: qsTr("My data")
            font.pixelSize: page.isNarrow ? 24 : 26
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Row {
            id: buttons
            anchors.right: parent.right
            spacing: 8
            Find {
                visible: !page.isNarrow && page.isLong
                width: Math.min(320, page.wide * 0.34)
                height: 44
            }
            PushButton {
                visible: App.myDataList.total > 1
                height: 44
                leftPadding: 14
                text: (page.isNarrow ? qsTr("Sort") : page.orders.find(one => one.key === App.myDataList.order)?.text ?? "") + " \u25be"
                Accessible.name: qsTr("Sorted by: %1").arg(page.orders.find(one => one.key === App.myDataList.order)?.text ?? "")
                onClicked: sorting.opened ? sorting.close() : sorting.open()
                ActionMenu {
                    id: sorting
                    options: page.orders
                    current: App.myDataList.order
                    onChosen: key => App.myDataList.order = key
                }
            }
            PushButton {
                width: 44
                height: 44
                leftPadding: 0
                text: "?"
                Accessible.name: qsTr("About this screen")
                onClicked: help.open()
            }
        }
    }

    Flickable {
        id: list
        anchors { top: header.bottom; topMargin: 12; bottom: parent.bottom }
        x: page.edge
        width: page.wide
        contentHeight: rows.height + page.bottomEdge + 16
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollBar {}
        Connections {
            target: App.myDataList
            function onSearchChanged() { list.contentY = 0 } // what was found starts at the top
        }
        Column {
            id: rows
            width: list.width
            Find {
                visible: page.isNarrow && page.isLong
                width: parent.width
            }
            Item {
                visible: !page.isNarrow && !page.isEmpty
                width: parent.width
                height: 32
                Words {
                    anchors.verticalCenter: parent.verticalCenter
                    width: implicitWidth
                    quiet: true
                    text: qsTr("Name")
                    font.pixelSize: 15
                }
                Cells {
                    x: parent.width - page.tableWidth
                    anchors.verticalCenter: parent.verticalCenter
                    texts: page.columns.map(column => column.title)
                }
            }
            Words {
                visible: page.isEmpty
                quiet: true
                text: qsTr("There is nothing here yet. What you import or log in a project shows up here, and other projects can use it too.")
            }
            Words {
                visible: App.myDataList.search !== "" && App.myDataList.found === 0
                quiet: true
                topPadding: 10
                text: qsTr("Nothing here has that in its name.")
            }
            Repeater {
                model: App.myDataList
                ManageRow {
                    id: row
                    required property var model
                    width: list.width
                    text: model.name
                    about: page.isNarrow ? model.about : ""
                    count: model.count
                    level: model.level
                    group: model.group
                    fold: model.fold
                    isMore: model.isMore
                    aside: page.isNarrow ? 0 : page.tableWidth - 30
                    Accessible.description: page.isNarrow || model.group !== "" ? "" : model.cells.join(", ")
                    onClicked: {
                        if (model.group !== "")
                            App.myDataList.toggle(model.group)
                        else
                            App.myDataList.picked = model.key
                    }
                    Cells {
                        visible: !page.isNarrow && row.model.group === ""
                        x: parent.width - page.tableWidth
                        anchors.verticalCenter: parent.verticalCenter
                        texts: row.model.cells
                    }
                }
            }
        }
    }

    Sheet {
        id: one

        readonly property var about: App.myDataList.details
        readonly property bool isThere: about.key !== undefined

        // It goes away by itself when what it is about does.
        onIsThereChanged: isThere ? open() : close()
        Component.onCompleted: if (isThere) open()
        onClosed: App.myDataList.picked = ""

        Words {
            text: (one.about.name ?? "") === "" ? qsTr("(no name)") : one.about.name
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: one.about.about ?? ""
        }
        Words { text: one.about.used ?? "" }
        Words {
            visible: (one.about.onlyIn ?? "") !== ""
            text: qsTr("Only %1 may use it.").arg(one.about.onlyIn ?? "")
        }
        PushButton {
            visible: (one.about.onlyIn ?? "") !== ""
            width: parent.width
            text: qsTr("Let every project use it")
            onClicked: App.shareWithAll(one.about.key)
        }
        PushButton {
            visible: one.about.deleted ?? false
            width: parent.width
            text: qsTr("Bring it back")
            onClicked: App.bringBackMemory(one.about.key)
        }
        PushButton {
            width: parent.width
            text: qsTr("Delete for good")
            Accessible.name: qsTr("Delete %1 for good").arg(one.about.name ?? "")
            onClicked: {
                const key = one.about.key // closing forgets it
                one.close()
                App.askToDelete(key)
            }
        }
        PushButton {
            width: parent.width
            chosen: true
            text: qsTr("Close")
            onClicked: one.close()
        }
    }

    Sheet {
        id: help
        Words {
            text: qsTr("My data")
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Words {
            text: qsTr("Everything you imported or logged is here once, and any project can use it. A new entry or a "
                     + "correction counts in all of them.")
        }
        Words { text: qsTr("Tap something to see which projects use it, or to delete it.") }
        PushButton {
            width: parent.width
            chosen: true
            text: qsTr("Close")
            onClicked: help.close()
        }
    }
}
