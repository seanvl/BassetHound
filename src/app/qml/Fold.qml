// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One line that opens to show more below it.
Column {
    id: fold

    property string title
    property bool isOpen: false
    default property alias content: inside.data

    width: parent ? parent.width : 0

    AbstractButton {
        id: line
        width: parent.width
        height: Math.max(48, name.height + 16)
        Accessible.role: Accessible.Button
        Accessible.name: fold.title + ", " + (fold.isOpen ? qsTr("open") : qsTr("closed"))
        onClicked: fold.isOpen = !fold.isOpen
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        background: Rectangle {
            color: line.hovered ? Theme.soft : "transparent"
            border { width: line.visualFocus ? 3 : 0; color: Theme.focus }
            Rectangle { width: parent.width; height: 1; color: Theme.line }
        }
        contentItem: Item {
            Words {
                id: name
                width: parent.width - 30
                anchors.verticalCenter: parent.verticalCenter
                text: fold.title
                font.weight: Font.DemiBold
            }
            Words {
                width: implicitWidth
                anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                quiet: true
                text: "\u203a"
                font.pixelSize: 24
                rotation: fold.isOpen ? 90 : 0
                Accessible.ignored: true
            }
        }
    }
    Column {
        id: inside
        visible: fold.isOpen
        width: parent.width
        spacing: 8
        topPadding: 4
        bottomPadding: 14
    }
}
