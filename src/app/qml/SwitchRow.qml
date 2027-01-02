// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A line with a switch, for something that is on or off.
AbstractButton {
    id: row

    property bool on: false
    property bool lined: true // with a line above it

    width: parent ? parent.width : implicitWidth
    implicitWidth: words.implicitWidth + 56
    height: Math.max(48, words.implicitHeight + 12)
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.checkable: true
    Accessible.checked: on
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    background: Rectangle {
        color: "transparent"
        radius: row.visualFocus ? 8 : 0
        border { width: row.visualFocus ? 3 : 0; color: Theme.focus }
        Rectangle { visible: row.lined; width: parent.width; height: 1; color: Theme.line }
    }
    contentItem: Item {
        Text {
            id: words
            anchors { left: parent.left; right: knob.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
            text: row.text
            color: Theme.ink
            font { pixelSize: 16; weight: Font.DemiBold }
            wrapMode: Text.Wrap
        }
        Knob {
            id: knob
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            on: row.on
        }
    }
}
