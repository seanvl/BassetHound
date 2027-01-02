// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Something to tap, with a quiet second line.
AbstractButton {
    id: tile

    property string about
    property string mark // at the end

    implicitHeight: Math.max(62, texts.height + 20)
    Accessible.role: Accessible.Button
    Accessible.name: [text, about].filter(part => part !== "").join(", ")
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    background: Rectangle {
        radius: 14
        color: tile.hovered || tile.pressed ? Theme.line : Theme.soft
        border { width: tile.visualFocus ? 3 : 0; color: Theme.focus }
    }
    contentItem: Item {
        Column {
            id: texts
            anchors { left: parent.left; leftMargin: 14; right: end.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            Words {
                text: tile.text
                maximumLineCount: 2 // the strength of a medication is at the end
                elide: Text.ElideRight
                font.weight: Font.DemiBold
            }
            Words {
                visible: text !== ""
                quiet: true
                text: tile.about
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.pixelSize: 14
            }
        }
        Words {
            id: end
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            width: implicitWidth
            text: tile.mark
            font { pixelSize: 18; weight: Font.Bold }
        }
    }
}
