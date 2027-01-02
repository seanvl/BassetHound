// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One thing that can go on the chart, with a tick box.
AbstractButton {
    id: row

    property string name
    text: name
    property string hint
    property bool isNew: false
    property bool on: false
    property var shape: []

    height: 54
    Accessible.role: Accessible.CheckBox
    Accessible.name: name + (isNew ? ", " + qsTr("new") : "") + (hint !== "" ? ", " + hint : "")
    Accessible.checkable: true
    Accessible.checked: on
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    background: Rectangle {
        color: row.hovered ? Theme.soft : "transparent"
        border.width: row.visualFocus ? 3 : 0
        border.color: Theme.focus
        radius: row.visualFocus ? 8 : 0
        Rectangle { width: parent.width; height: 1; color: Theme.line }
    }
    contentItem: Item {
        TickBox {
            id: box
            anchors.verticalCenter: parent.verticalCenter
            on: row.on
        }
        Column {
            anchors {
                left: box.right; leftMargin: 12
                right: sketch.left; rightMargin: 10
                verticalCenter: parent.verticalCenter
            }
            Row {
                id: line
                width: parent.width
                spacing: 7
                Words {
                    width: Math.min(implicitWidth, line.width - (mark.visible ? mark.width + 7 : 0))
                    text: row.name
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font { pixelSize: 16; weight: Font.DemiBold }
                }
                Badge {
                    id: mark
                    visible: row.isNew
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("New")
                }
            }
            Words {
                visible: row.hint !== ""
                quiet: true
                text: row.hint
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.pixelSize: 13
            }
        }
        Sketch {
            id: sketch
            visible: row.shape.length > 1
            width: visible ? 64 : 0
            height: 24
            values: row.shape
            ink: Theme.muted
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        }
    }
}
