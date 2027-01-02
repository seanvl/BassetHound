// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One row of a long list: a heading that opens and closes, or one thing.
AbstractButton {
    id: row

    property string about // a quiet second line
    property string count // at the end
    property int level: 0
    property string group // of a heading
    property string fold // "open", "closed", or empty if it does neither
    property bool isMore: false
    property bool isPicked: false
    property bool ticks: false // with a box to tick instead of an arrow
    property bool isOneOf: false // and only one of them at a time
    property bool switches: false // or with a switch at the end
    property bool isTicked: false // or switched on
    property real aside: 0 // room for what a table shows after the name
    readonly property bool isHeading: group !== ""
    readonly property real indent: level * 14

    height: about !== "" ? 56 : isHeading && level === 0 ? 50 : 46
    enabled: !isHeading || fold !== ""
    Accessible.role: isHeading && fold === "" ? Accessible.Heading : Accessible.Button
    Accessible.name: [text, about, count, fold === "open" ? qsTr("open") : fold === "closed" ? qsTr("closed") : ""]
        .filter(part => part !== "").join(", ")
    Accessible.checkable: (ticks || switches) && !isHeading
    Accessible.checked: isTicked
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    background: Item {
        Rectangle { // the line above it
            visible: !row.isPicked && !(row.isHeading && row.level === 0)
            x: row.indent
            width: parent.width - x
            height: 1
            color: Theme.line
        }
        Rectangle {
            x: Math.max(0, row.indent - 10)
            width: parent.width - x
            height: parent.height
            radius: 12
            color: row.isPicked ? Theme.dateFill : row.hovered ? Theme.soft : "transparent"
            border { width: row.visualFocus ? 3 : 0; color: Theme.focus }
        }
    }
    contentItem: Item {
        Chevron {
            id: arrow
            visible: row.fold !== ""
            x: row.indent
            anchors.verticalCenter: parent.verticalCenter
            turned: row.fold === "open"
        }
        TickBox {
            id: box
            visible: row.ticks && !row.isHeading
            x: row.indent
            anchors.verticalCenter: parent.verticalCenter
            on: row.isTicked
            isRound: row.isOneOf
        }
        Column {
            anchors {
                left: parent.left; leftMargin: row.indent + (arrow.visible ? 22 : box.visible ? 38 : 0)
                right: number.left; rightMargin: 10 + (row.isHeading ? 0 : row.aside); verticalCenter: parent.verticalCenter
            }
            Words {
                text: row.text
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.weight: row.isHeading && !row.isMore ? Font.Bold : Font.DemiBold
            }
            Words {
                visible: row.about !== ""
                quiet: true
                text: row.about
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.pixelSize: 14
            }
        }
        Words {
            id: number
            anchors { right: knob.visible ? knob.left : next.visible ? next.left : parent.right; rightMargin: knob.visible || next.visible ? 10 : 4; verticalCenter: parent.verticalCenter }
            width: implicitWidth
            quiet: true
            text: row.count
            wrapMode: Text.NoWrap
            font.pixelSize: 14
        }
        Knob {
            id: knob
            visible: row.switches && !row.isHeading
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            on: row.isTicked
        }
        Chevron {
            id: next
            visible: !row.isHeading && !row.ticks && !row.switches
            anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
        }
    }
}
