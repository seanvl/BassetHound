// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One answer to choose, with a few words about it.
AbstractButton {
    id: option

    property bool chosen: false
    property bool isUsual: false
    property string hint: ""

    width: parent ? parent.width : implicitWidth
    implicitHeight: Math.max(52, words.height + 18)
    Accessible.role: Accessible.RadioButton
    Accessible.name: text + (isUsual ? ". " + qsTr("The usual answer") : "")
    Accessible.description: hint
    Accessible.checkable: true
    Accessible.checked: chosen
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    contentItem: Item {
        Rectangle {
            id: mark
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            width: 24
            height: 24
            radius: 12
            color: Theme.back
            border { width: option.chosen ? 7 : 1.5; color: option.chosen ? Theme.ink : Theme.muted }
        }
        Column {
            id: words
            anchors { left: mark.right; leftMargin: 12; right: usual.visible ? usual.left : parent.right; rightMargin: 14 }
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Words {
                text: option.text
                font { pixelSize: 16; weight: Font.DemiBold }
            }
            Words {
                visible: option.hint !== ""
                quiet: true
                font.pixelSize: 15
                text: option.hint
            }
        }
        Badge {
            id: usual
            visible: option.isUsual
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            text: qsTr("Usual")
        }
    }
    background: Rectangle {
        radius: 14
        color: option.chosen || option.hovered ? Theme.soft : Theme.back
        border.width: option.visualFocus ? 3 : option.chosen ? 2 : 1.5
        border.color: option.visualFocus ? Theme.focus : option.chosen ? Theme.ink : Theme.line
    }
}
