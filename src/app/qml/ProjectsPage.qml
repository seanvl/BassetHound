// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

ListView {
    id: page

    property real bottomEdge: 0
    readonly property real margin: Math.max(16, Math.min(32, width * 0.03))
    readonly property real side: Math.max(margin, (width - 900) / 2)
    readonly property bool first: App.list.total === 0 && App.list.folderCount === 0
    readonly property var periods: [qsTr("Any time"), qsTr("Past 7 days"), qsTr("Past 30 days"),
        qsTr("Past year"), qsTr("More than a year ago")]

    model: App.list
    // No row is the current one, so none can take the focus from the search box.
    currentIndex: -1
    keyNavigationEnabled: false
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.vertical: ScrollBar {}

    delegate: ProjectRow {
        id: row
        x: page.side
        width: page.width - 2 * page.side
        onEditing: {
            // The row can go away while the dialog is open, so this is a copy.
            remove.item = { itemId: row.itemId, name: row.name, isFolder: row.isFolder, holds: row.holds,
                            description: row.description, favorite: row.favorite, count: row.count }
            edit.openFor(remove.item, row.isFolder)
        }
    }

    header: Item {
        width: page.width
        height: top.height + page.margin + 12
        // Opening the filters makes this taller. Keep its top in sight.
        onHeightChanged: Qt.callLater(() => { if (page.contentY < 0) page.positionViewAtBeginning() })

        Column {
            id: top
            x: page.side
            y: page.margin
            width: parent.width - 2 * page.side
            spacing: 14

            Title { text: page.first ? qsTr("Basset Hound") : qsTr("Projects") }
            Words {
                visible: page.first
                quiet: true
                font.pixelSize: 18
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
            Row {
                spacing: 10
                PushButton {
                    look: "main"
                    text: qsTr("New project")
                    onClicked: edit.openFor(null, false)
                }
                PushButton {
                    height: 54
                    visible: !page.first
                    text: qsTr("New folder")
                    onClicked: edit.openFor(null, true)
                }
            }
            PushButton {
                visible: App.myData.items.length > 0
                text: qsTr("My data")
                onClicked: App.showMyData()
            }

            Grid {
                id: tools
                readonly property bool wide: width >= 620
                visible: App.list.total > 1 || App.list.narrowed
                width: parent.width
                columns: 2
                spacing: 12
                Field {
                    id: search
                    width: tools.width - sorting.width - 12
                    label: qsTr("Search")
                    placeholder: tools.wide ? qsTr("Name, description, folder or data") : qsTr("Any word")
                    hints: Qt.ImhNoPredictiveText
                    onEdited: text => App.list.search = text
                    Component.onCompleted: text = App.list.search
                    Connections {
                        target: App.list
                        function onViewChanged() {
                            if (search.text !== App.list.search)
                                search.text = App.list.search
                        }
                    }
                }
                Choice {
                    id: sorting
                    width: tools.wide ? 200 : 150
                    label: qsTr("Sort by")
                    options: [qsTr("Last opened"), qsTr("Newest"), qsTr("Name")]
                    current: App.list.sort
                    onChosen: index => App.list.sort = index
                }
            }
            Flow {
                visible: tools.visible
                width: parent.width
                spacing: 10
                PushButton {
                    text: qsTr("\u2605 Favorites")
                    chosen: App.list.onlyFavorites
                    Accessible.name: qsTr("Show only favorites")
                    Accessible.checkable: true
                    Accessible.checked: chosen
                    onClicked: App.list.onlyFavorites = !App.list.onlyFavorites
                }
                PushButton {
                    id: dates
                    property bool open: App.list.openedFilter > 0 || App.list.createdFilter > 0
                    text: qsTr("Filter by date")
                    chosen: App.list.openedFilter > 0 || App.list.createdFilter > 0
                    Accessible.checkable: true
                    Accessible.checked: open
                    onClicked: open = !open
                }
            }
            Grid {
                visible: tools.visible && dates.open
                width: parent.width
                columns: 2
                spacing: 12
                Choice {
                    width: (parent.width - 12) / 2
                    label: qsTr("Last opened")
                    options: page.periods
                    current: App.list.openedFilter
                    onChosen: index => App.list.openedFilter = index
                }
                Choice {
                    width: (parent.width - 12) / 2
                    label: qsTr("Created")
                    options: page.periods
                    current: App.list.createdFilter
                    onChosen: index => App.list.createdFilter = index
                }
            }
            Row {
                visible: App.list.narrowed
                spacing: 16
                Words {
                    width: implicitWidth
                    height: 46
                    verticalAlignment: Text.AlignVCenter
                    quiet: true
                    text: App.list.matching === 0 ? qsTr("No project matches")
                        : qsTr("%1 of %2 projects").arg(App.list.matching).arg(App.list.total)
                }
                PushButton {
                    look: "link"
                    text: qsTr("Show all")
                    onClicked: App.list.clear()
                }
            }
        }
    }

    footer: Item {
        width: page.width
        height: last.height + 2 * page.margin + page.bottomEdge
        Column {
            id: last
            x: page.side
            y: page.margin
            PushButton {
                look: "link"
                text: qsTr("Try it with made-up data")
                onClicked: App.openSample()
            }
            PushButton {
                visible: App.myData.deletedProjects.length > 0
                look: "link"
                text: qsTr("Deleted projects")
                onClicked: deleted.open()
            }
        }
    }

    EditDialog {
        id: edit
        onRemoving: remove.open()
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
