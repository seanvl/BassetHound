// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Things to do or to choose from, below the button it belongs to.
Popup {
    id: menu

    property var options: [] // of key and text
    property var current // the key of the one that is chosen, if they are choices
    signal chosen(var key)

    y: parent ? parent.height + 6 : 0
    x: parent ? parent.width - width : 0
    width: Math.max(180, rows.implicitWidth + 2 * padding)
    margins: 8
    padding: 6
    focus: true
    // Pressing the button again closes it too, so the button is not "outside".
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    background: Rectangle {
        radius: 16
        color: Theme.back
        border { width: 1.5; color: Theme.line }
    }
    contentItem: Column {
        id: rows
        Repeater {
            model: menu.options
            AbstractButton {
                id: row
                required property var modelData
                readonly property bool isChosen: menu.current !== undefined && menu.current === modelData.key
                implicitWidth: words.implicitWidth + 28
                width: menu.availableWidth
                height: 46
                text: modelData.text
                Accessible.role: Accessible.MenuItem
                Accessible.name: text
                Accessible.checkable: menu.current !== undefined
                Accessible.checked: isChosen
                onClicked: {
                    const key = modelData.key // closing can take this row away
                    menu.close()
                    menu.chosen(key)
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                background: Rectangle {
                    radius: 11
                    color: row.isChosen ? Theme.ink : row.hovered ? Theme.soft : "transparent"
                    border { width: row.visualFocus ? 3 : 0; color: Theme.focus }
                }
                contentItem: Text {
                    id: words
                    leftPadding: 14
                    text: row.text
                    color: row.isChosen ? Theme.back : Theme.ink
                    font { pixelSize: 16; weight: Font.DemiBold }
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
