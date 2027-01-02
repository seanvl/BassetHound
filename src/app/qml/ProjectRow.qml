// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One project, folder or heading in the list, in one line where there is room.
Item {
    id: row

    required property string itemId
    required property string name
    required property bool isFolder
    required property bool isHeading
    required property int depth
    required property bool open
    required property int count
    required property int starred
    required property string holds
    required property string description
    required property bool favorite
    required property string path
    required property string date
    required property string opened
    required property string created
    property real inset: 0 // room at the left for what is pointed at. A list may ignore the x of a row.
    signal menuWanted(Item button)

    readonly property bool opens: isFolder || isHeading
    readonly property bool hasHolds: body.width >= 700 // in a column of its own
    readonly property bool hasAbout: body.width >= 1000
    readonly property string second: opens ? "" : [path === "" ? "" : qsTr("In %1").arg(path),
        hasAbout ? "" : description !== "" ? description.replace(/\s+/g, " ") : hasHolds ? "" : contents]
        .filter(text => text !== "").join(" \u00b7 ")
    readonly property string contents: holds === "" ? qsTr("Nothing in it yet") : holds
    readonly property string size: isHeading ? count
        : count === 0 ? qsTr("empty") : starred === 0 ? count
        : starred === count ? qsTr("%1 in Favorites").arg(starred) : qsTr("%1, and %2 in Favorites").arg(count - starred).arg(starred)

    height: second !== "" ? 58 : 48

    component Cell: Words {
        quiet: true
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        font.pixelSize: 15
        anchors.verticalCenter: parent.verticalCenter
    }

    Item {
        id: body
        x: row.inset
        width: row.width - x
        height: row.height
        AbstractButton {
            id: main
            // Deep folders stay readable on a phone.
            x: Math.min(row.depth, 6) * (row.hasHolds ? 24 : 16)
            width: body.width - x - buttons.width
            height: row.height
            Accessible.name: row.opens ? (row.open ? qsTr("Close %1") : qsTr("Open %1")).arg(row.name) : qsTr("Open %1").arg(row.name)
            Accessible.description: row.opens ? row.size
                : [row.path === "" ? "" : qsTr("In %1").arg(row.path), row.description, row.contents, row.opened === "" ? "" : qsTr("Opened %1").arg(row.opened),
                   row.created === "" ? "" : qsTr("Created %1").arg(row.created)].filter(text => text !== "").join(". ")
            onClicked: {
                if (row.opens)
                    App.list.setOpen(row.itemId, !row.open)
                else
                    App.openProject(row.itemId)
            }
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()

            background: Rectangle {
                x: -8
                width: parent.width + 8
                radius: 12
                color: main.hovered || main.down ? Theme.soft : "transparent"
                border { width: main.visualFocus ? 3 : 0; color: Theme.focus }
            }
            contentItem: Item {
                Chevron {
                    id: arrow
                    visible: row.opens
                    x: 2
                    anchors.verticalCenter: parent.verticalCenter
                    turned: row.open
                }
                // A small folder.
                Item {
                    visible: row.isFolder
                    x: 26
                    width: 20
                    height: 15
                    anchors.verticalCenter: parent.verticalCenter
                    Rectangle { width: 10; height: 7; radius: 2; color: Theme.up }
                    Rectangle { y: 3; width: 20; height: 12; radius: 2; color: Theme.up }
                }
                Column {
                    id: words
                    x: row.isFolder ? 56 : row.isHeading ? 24 : 0
                    width: (row.opens ? parent.width - x - 8 - number.width
                        : row.hasHolds ? body.width * (row.hasAbout ? 0.2 : 0.42) - main.x : date.x) - 14
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 1
                    Words {
                        id: title
                        width: row.opens ? Math.min(implicitWidth, parent.width) : parent.width
                        text: row.name
                        wrapMode: Text.NoWrap
                        elide: Text.ElideRight
                        font { pixelSize: 17; weight: Font.Bold }
                    }
                    Words {
                        visible: row.second !== ""
                        quiet: true
                        text: row.second
                        wrapMode: Text.NoWrap
                        elide: Text.ElideRight
                        font.pixelSize: 14
                    }
                }
                Cell {
                    id: number
                    visible: row.opens
                    x: words.x + title.width + 9
                    width: implicitWidth
                    text: row.opens ? row.size : ""
                }
                Cell {
                    visible: row.hasAbout && !row.opens
                    x: body.width * 0.2 - main.x
                    width: body.width * 0.38 - 14
                    quiet: false
                    text: row.description.replace(/\s+/g, " ")
                }
                Cell {
                    visible: row.hasHolds && !row.opens
                    x: body.width * (row.hasAbout ? 0.58 : 0.42) - main.x
                    width: date.x - x - 14
                    text: row.contents
                }
                Cell {
                    id: date
                    visible: !row.opens
                    x: parent.width - width - (row.hasHolds ? 0 : 6)
                    width: row.hasHolds ? 110 : implicitWidth
                    text: row.date
                }
            }
        }
        Row {
            id: buttons
            x: body.width - width + (row.hasHolds ? 0 : 6)
            anchors.verticalCenter: parent.verticalCenter
            PushButton {
                visible: !row.opens
                look: "link"
                width: row.hasHolds ? 44 : 40
                height: 44
                leftPadding: 10
                text: row.favorite ? "\u2605" : "\u2606"
                font.pixelSize: 22
                underlined: false
                ink: row.favorite ? Theme.up : Theme.muted
                Accessible.name: (row.favorite ? qsTr("Remove %1 from favorites") : qsTr("Add %1 to favorites")).arg(row.name)
                onClicked: App.setFavorite(row.itemId, !row.favorite)
            }
            PushButton {
                id: more
                visible: !row.isHeading
                look: "link"
                width: row.hasHolds ? 44 : 40
                height: 44
                leftPadding: 10
                text: "\u2022\u2022\u2022"
                font.pixelSize: 13
                underlined: false
                Accessible.name: qsTr("More for %1").arg(row.name)
                onClicked: row.menuWanted(more)
            }
        }
        Rectangle {
            y: parent.height - 1
            x: main.x
            width: parent.width - x
            height: 1
            color: Theme.line
        }
    }
}
