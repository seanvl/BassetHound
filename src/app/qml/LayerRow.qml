// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One thing that can go on the chart, with a tick box or a switch.
AbstractButton {
    id: row

    property bool ticks: false
    property string name
    property string hint
    property bool isNew: false
    property bool on: false
    property var shape: []

    height: ticks || hint !== "" ? 54 : 46
    Accessible.role: ticks ? Accessible.CheckBox : Accessible.Button
    Accessible.name: name + (isNew ? ", " + qsTr("new") : "") + (hint !== "" ? ", " + hint : "")
                     + (ticks ? "" : ", " + (on ? qsTr("on the chart") : qsTr("not on the chart")))
    Accessible.checkable: ticks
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
        Rectangle {
            id: box
            visible: row.ticks
            width: visible ? 26 : 0
            height: 26
            radius: 8
            anchors.verticalCenter: parent.verticalCenter
            color: row.on ? Theme.ink : "transparent"
            border { width: 2; color: row.on ? Theme.ink : Theme.muted }
            Text {
                anchors.centerIn: parent
                visible: row.on
                text: "\u2713"
                color: Theme.back
                font { pixelSize: 17; weight: Font.Bold }
            }
        }
        Column {
            anchors {
                left: box.right; leftMargin: row.ticks ? 12 : 0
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
            visible: row.ticks && row.shape.length > 1
            width: visible ? 64 : 0
            height: 24
            values: row.shape
            ink: Theme.muted
            anchors { right: knob.left; verticalCenter: parent.verticalCenter }
        }
        Rectangle {
            id: knob
            visible: !row.ticks
            width: visible ? 44 : 0
            height: 26
            radius: 13
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            color: row.on ? Theme.layer : Theme.off
            Rectangle {
                x: row.on ? parent.width - width - 3 : 3
                y: 3
                width: 20
                height: 20
                radius: 10
                color: "#ffffff"
            }
        }
    }
}
