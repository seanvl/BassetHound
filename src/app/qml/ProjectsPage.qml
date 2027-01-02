// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Every project: the favorites first, and the others in their folders.
Item {
    id: page

    property real bottomEdge: 0
    readonly property bool isNarrow: width < 700
    readonly property real margin: isNarrow ? 16 : 24
    readonly property real wide: Math.min(1340, width - 2 * margin)
    readonly property real edge: (width - wide) / 2
    readonly property bool first: App.list.total === 0 && App.list.folderCount === 0
    readonly property bool hasTools: App.list.total > 1 || App.list.narrowed
    readonly property bool hasMyData: App.myData.items.length > 0
    readonly property var orders: [qsTr("Last opened"), qsTr("Newest"), qsTr("Name")]
    readonly property var periods: [qsTr("Any time"), qsTr("Past 7 days"), qsTr("Past 30 days"),
        qsTr("Past year"), qsTr("More than a year ago")]

    component Find: Search {
        height: 44
        placeholderText: qsTr("Find a project or data")
        text: App.list.search
        onTextEdited: App.list.search = text
    }
    component Sort: PushButton {
        id: sort
        height: 44
        leftPadding: 14
        text: (page.isNarrow ? qsTr("Sort") : page.orders[App.list.sort]) + " \u25be"
        Accessible.name: qsTr("Sorted by: %1").arg(page.orders[App.list.sort])
        onClicked: sorting.opened ? sorting.close() : sorting.open()
        ActionMenu {
            id: sorting
            options: page.orders.map((text, index) => ({key: index, text: text}))
            current: App.list.sort
            onChosen: key => App.list.sort = key
        }
    }

    Item {
        id: header
        x: page.edge
        y: page.isNarrow ? 12 : 20
        width: page.wide
        height: page.isNarrow && page.hasTools ? 98 : 44
        Title {
            anchors { left: parent.left; right: buttons.left; rightMargin: 8 }
            y: (44 - height) / 2
            text: page.first ? qsTr("Basset Hound") : qsTr("Projects")
            font.pixelSize: page.isNarrow ? 24 : 26
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Row {
            id: buttons
            anchors.right: parent.right
            spacing: 8
            Find {
                visible: !page.isNarrow && page.hasTools
                width: Math.min(300, page.wide * 0.27)
            }
            Sort { visible: !page.isNarrow && page.hasTools }
            PushButton {
                visible: !page.isNarrow && page.hasMyData
                height: 44
                leftPadding: 14
                text: qsTr("My data")
                onClicked: App.showMyData()
            }
            PushButton {
                visible: !page.first
                height: 44
                leftPadding: 14
                look: "main"
                font.pixelSize: 16
                text: "+ " + qsTr("New")
                Accessible.name: qsTr("New project")
                onClicked: edit.openFor(null, false)
            }
            PushButton {
                visible: !page.first || more.options.length > 2
                width: 44
                height: 44
                leftPadding: 0
                font.pixelSize: 13
                text: "\u2022\u2022\u2022"
                Accessible.name: qsTr("More")
                onClicked: more.opened ? more.close() : more.open()
                ActionMenu {
                    id: more
                    options: [page.isNarrow && page.hasMyData ? {key: "data", text: qsTr("My data")} : null,
                        {key: "folder", text: qsTr("New folder")},
                        page.hasTools ? {key: "dates", text: qsTr("Filter by date")} : null,
                        {key: "sample", text: qsTr("Try it with made-up data")},
                        App.myData.deletedProjects.length > 0 ? {key: "deleted", text: qsTr("Deleted projects")} : null]
                        .filter(option => option !== null)
                    onChosen: key => {
                        if (key === "data")
                            App.showMyData()
                        else if (key === "folder")
                            edit.openFor(null, true)
                        else if (key === "dates")
                            dates.open()
                        else if (key === "sample")
                            App.openSample()
                        else
                            deleted.open()
                    }
                }
            }
        }
        Find {
            visible: page.isNarrow && page.hasTools
            y: 54
            width: parent.width - order.width - 8
        }
        Sort {
            id: order
            visible: page.isNarrow && page.hasTools
            anchors.right: parent.right
            y: 54
        }
    }

    ListView {
        id: list
        anchors { top: header.bottom; topMargin: 8; bottom: parent.bottom }
        x: page.edge - 8 // room for what is pointed at
        width: page.wide + 8
        bottomMargin: page.bottomEdge + 16
        model: App.list
        // No row is the current one, so none can take the focus from the search box.
        currentIndex: -1
        keyNavigationEnabled: false
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollBar {}

        delegate: ProjectRow {
            id: row
            x: 8
            width: page.wide
            onMenuWanted: button => {
                // The row can go away while the menu or a dialog is open, so this is a copy.
                rowMenu.item = { itemId: row.itemId, name: row.name, isFolder: row.isFolder, holds: row.holds,
                                 description: row.description, favorite: row.favorite, count: row.count }
                const place = button.mapToItem(page, button.width, button.height)
                spot.x = place.x
                spot.y = place.y
                rowMenu.open()
            }
        }

        header: Item {
            width: list.width
            height: top.height > 0 ? top.height + 12 : 0
            // Keep its top in sight when it grows.
            onHeightChanged: Qt.callLater(() => { if (list.contentY < 0) list.positionViewAtBeginning() })
            Column {
                id: top
                x: 8
                width: page.first ? Math.min(page.wide, 760) : page.wide
                spacing: 14
                Words {
                    visible: page.first
                    text: qsTr("Bring in records that have a date, tidy them up, and see them on one chart.")
                }
                // Has to name every way in which data can leave the device. See README.md.
                Words {
                    visible: page.first
                    quiet: true
                    text: qsTr("Basset Hound keeps your data on this device. Nothing leaves it unless you explicitly turn "
                             + "on saving data to Apple Health or look up weather data which will need to send the "
                             + "location of your choosing to the services we use for gathering this information. If you "
                             + "back up your device, for example to iCloud, the backup includes your Basset Hound data.")
                }
                ErrorText { text: App.notice }
                PushButton {
                    visible: App.hasCopy
                    text: qsTr("Go on with the copy")
                    onClicked: App.useCopy()
                }
                Flow {
                    visible: page.first
                    width: parent.width
                    spacing: 12
                    PushButton {
                        look: "main"
                        text: qsTr("New project")
                        onClicked: edit.openFor(null, false)
                    }
                    PushButton {
                        height: 54
                        text: qsTr("Try it with made-up data")
                        onClicked: App.openSample()
                    }
                }
                Row {
                    visible: App.list.narrowed
                    spacing: 16
                    Words {
                        width: implicitWidth
                        height: 44
                        verticalAlignment: Text.AlignVCenter
                        quiet: true
                        text: App.list.matching === 0 ? qsTr("No project matches")
                            : qsTr("%1 of %2 projects").arg(App.list.matching).arg(App.list.total)
                    }
                    PushButton {
                        look: "link"
                        height: 44
                        text: qsTr("Show all")
                        onClicked: App.list.clear()
                    }
                }
            }
        }
    }

    Item { // where the menu of a row opens
        id: spot
        ActionMenu {
            id: rowMenu
            property var item: ({})
            options: [{key: "edit", text: item.isFolder ? qsTr("Edit folder") : qsTr("Edit project")},
                {key: "delete", text: qsTr("Delete")}]
            onChosen: key => {
                remove.item = item
                if (key === "edit")
                    edit.openFor(item, item.isFolder)
                else
                    remove.open()
            }
        }
    }
    EditDialog {
        id: edit
        onRemoving: remove.open()
    }
    Sheet {
        id: dates
        Words {
            text: qsTr("Filter by date")
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Choice {
            width: parent.width
            label: qsTr("Last opened")
            options: page.periods
            current: App.list.openedFilter
            onChosen: index => App.list.openedFilter = index
        }
        Choice {
            width: parent.width
            label: qsTr("Created")
            options: page.periods
            current: App.list.createdFilter
            onChosen: index => App.list.createdFilter = index
        }
        PushButton {
            width: parent.width
            chosen: true
            text: qsTr("Close")
            onClicked: dates.close()
        }
    }
    AskDialog {
        id: remove
        property var item: ({})
        heading: qsTr("Delete %1?").arg(item.name)
        body: item.isFolder
            ? (item.count > 0 ? qsTr("No project is deleted. What is in the folder moves up to where the folder was.")
                              : qsTr("There are no projects in it. Any folders in it move up to where it was."))
            : (item.holds ? qsTr("Its data stays in My data: %1.").arg(item.holds) + " " : "")
              + qsTr("You can bring the project back for 30 days, under \u201cDeleted projects\u201d.")
        action: item.isFolder ? qsTr("Delete folder") : qsTr("Delete project")
        onAgreed: {
            if (item.isFolder)
                App.deleteFolder(item.itemId)
            else
                App.deleteProject(item.itemId)
        }
    }
    Sheet {
        id: deleted
        readonly property var projects: App.myData.deletedProjects
        onProjectsChanged: {
            if (projects.length === 0)
                close()
        }
        Words {
            text: qsTr("Deleted projects")
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("A deleted project can come back for 30 days, with the way it showed everything.")
        }
        Repeater {
            model: deleted.projects
            PushButton {
                required property var modelData
                width: parent.width
                text: qsTr("Bring back %1").arg(modelData.name)
                hint: modelData.when
                onClicked: App.bringBackProject(modelData.id)
            }
        }
        PushButton {
            width: parent.width
            chosen: true
            text: qsTr("Close")
            onClicked: deleted.close()
        }
    }
}
