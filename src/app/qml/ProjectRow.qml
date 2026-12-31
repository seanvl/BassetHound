// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One project or folder in the list.
Item {
    id: row

    required property string itemId
    required property string name
    required property bool isFolder
    required property int depth
    required property bool open
    required property int count
    required property string holds
    required property string description
    required property bool favorite
    required property string path
    required property string opened
    required property string created
    signal editing()

    readonly property bool wide: width >= 620
    readonly property string dates: [opened === "" ? "" : qsTr("Opened %1").arg(opened),
                                     created === "" ? "" : qsTr("Created %1").arg(created)]
        .filter(text => text !== "").join("\n")

    height: Math.max(56, words.height + 20)

    AbstractButton {
        id: main
        // Deep folders stay readable on a phone.
        x: Math.min(row.depth, 6) * (row.wide ? 26 : 16)
        width: row.width - x - buttons.width - 4
        height: row.height
        Accessible.name: row.isFolder
            ? (row.open ? qsTr("Close folder %1") : qsTr("Open folder %1")).arg(row.name)
            : qsTr("Open %1").arg(row.name)
        Accessible.description: row.isFolder ? size.text : row.dates
        onClicked: {
            if (row.isFolder)
                App.list.setOpen(row.itemId, !row.open)
            else
                App.openProject(row.itemId)
        }
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()

        background: Rectangle {
            radius: 12
            color: main.hovered || main.down ? Theme.soft : "transparent"
            border.width: main.visualFocus ? 3 : 0
            border.color: Theme.focus
        }
        contentItem: Item {
            Text {
                id: arrow
                visible: row.isFolder
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                text: "\u203a"
                rotation: row.open ? 90 : 0
                color: Theme.muted
                font { pixelSize: 24; weight: Font.Bold }
            }
            // A small folder.
            Item {
                id: icon
                visible: row.isFolder
                x: 26
                width: 22
                height: 17
                anchors.verticalCenter: parent.verticalCenter
                Rectangle { width: 11; height: 8; radius: 2; color: Theme.up }
                Rectangle { y: 3; width: 22; height: 14; radius: 3; color: Theme.up }
            }
            Column {
                id: words
                x: row.isFolder ? 58 : 10
                width: parent.width - x - 10 - (side.visible ? side.width + 14 : 0)
                anchors.verticalCenter: parent.verticalCenter
                spacing: 1
                Words {
                    text: row.name
                    font { pixelSize: 18; weight: Font.Bold }
                    maximumLineCount: 1
                    elide: Text.ElideRight
                }
                Words {
                    id: size
                    visible: row.isFolder
                    quiet: true
                    font.pixelSize: 14
                    text: row.count === 0 ? qsTr("No projects") : row.count === 1 ? qsTr("1 project")
                                          : qsTr("%1 projects").arg(row.count)
                }
                Words {
                    visible: text !== ""
                    quiet: true
                    font.pixelSize: 14
                    text: row.path === "" ? "" : qsTr("In %1").arg(row.path)
                    maximumLineCount: 1
                    elide: Text.ElideMiddle
                }
                Words {
                    visible: text !== ""
                    font.pixelSize: 15
                    text: row.description
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Words {
                    visible: !row.isFolder
                    quiet: true
                    font.pixelSize: 14
                    text: row.holds === "" ? qsTr("Nothing in it yet") : row.holds
                    maximumLineCount: 1
                    elide: Text.ElideRight
                }
                Words {
                    visible: !row.isFolder && !row.wide && text !== ""
                    quiet: true
                    font.pixelSize: 13
                    text: row.dates
                }
            }
            Words {
                id: side
                visible: !row.isFolder && row.wide
                width: 160
                x: parent.width - width - 10
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignRight
                quiet: true
                font.pixelSize: 14
                text: row.dates
            }
        }
    }
    Row {
        id: buttons
        x: row.width - width
        anchors.verticalCenter: parent.verticalCenter
        PushButton {
            visible: !row.isFolder
            look: "link"
            width: 40
            text: row.favorite ? "\u2605" : "\u2606"
            font.pixelSize: 24
            underlined: false
            ink: row.favorite ? Theme.up : Theme.muted
            Accessible.name: (row.favorite ? qsTr("Remove %1 from favorites") : qsTr("Add %1 to favorites")).arg(row.name)
            onClicked: App.list.setFavorite(row.itemId, !row.favorite)
        }
        PushButton {
            look: "link"
            width: 40
            text: qsTr("Edit")
            Accessible.name: qsTr("Edit %1").arg(row.name)
            onClicked: row.editing()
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
