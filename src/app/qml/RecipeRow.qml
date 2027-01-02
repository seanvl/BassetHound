// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One recipe in the list: what it is, whether the project uses it, and what is wrong with it.
Item {
    id: row

    property string name
    property string about
    property string state
    property bool isUsed: false
    property var mistakes: []
    property string action // the button, if it has one
    property var others: [] // what is in the menu, as key and text

    signal acted
    signal chosen(string key)

    readonly property bool isNarrow: width < 660

    width: parent ? parent.width : 0
    height: words.height + 24 + (isNarrow && below.visible ? 52 : 0)

    Rectangle { width: parent.width; height: 1; color: Theme.line }
    Column {
        id: words
        y: 12
        width: parent.width - (row.isNarrow ? 52 : buttons.width + 16)
        spacing: 3
        Flow {
            width: parent.width
            spacing: 8
            Words {
                width: Math.min(implicitWidth, parent.width)
                text: row.name
                font { pixelSize: 17; weight: Font.Bold }
            }
            Badge {
                visible: row.isUsed
                text: qsTr("In use")
            }
        }
        Words {
            quiet: true
            text: row.about
            font.pixelSize: 15
        }
        Repeater {
            model: row.mistakes
            ErrorText {
                required property string modelData
                text: modelData
            }
        }
        Words {
            visible: text !== ""
            text: row.state
            font.pixelSize: 15
        }
    }
    Row {
        id: buttons
        y: 12
        anchors.right: parent.right
        spacing: 8
        PushButton {
            visible: row.action !== "" && !row.isNarrow
            height: 44
            text: row.action
            Accessible.name: qsTr("%1: %2").arg(row.name).arg(text)
            onClicked: row.acted()
        }
        PushButton {
            visible: row.others.length > 0
            width: 44
            height: 44
            leftPadding: 0
            font.pixelSize: 13
            text: "\u2022\u2022\u2022"
            Accessible.name: qsTr("More for %1").arg(row.name)
            onClicked: menu.opened ? menu.close() : menu.open()
            ActionMenu {
                id: menu
                options: row.others
                onChosen: key => row.chosen(key)
            }
        }
    }
    PushButton {
        id: below
        visible: row.action !== "" && row.isNarrow
        y: words.y + words.height + 8
        height: 44
        text: row.action
        Accessible.name: qsTr("%1: %2").arg(row.name).arg(text)
        onClicked: row.acted()
    }
}
