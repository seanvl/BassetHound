// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import BassetHound

// A window over the page. Its title and its buttons stay in sight, and what is between them
// scrolls if it has to. With a keyboard on the screen it moves into the space above that.
Popup {
    id: sheet

    default property alias content: column.data
    property alias footer: buttons.data // the main one first, which puts it at the right
    property string title
    // For one that only shows something: a button next to the title. A tap outside closes it too.
    property string closeText

    // Not from the item inside, which gets its size while the height is being worked out.
    readonly property real inside: width - 2 * padding
    readonly property real topHeight: top.visible ? top.height + 14 : 0
    readonly property real footHeight: buttons.height > 0 ? buttons.height + 16 : 0

    property real covered: Keyboard.covers
    Behavior on covered {
        enabled: sheet.opened
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }
    readonly property WindowEdges edges: WindowEdges { window: sheet.parent ? sheet.parent.Window.window : null }
    readonly property real free: parent ? parent.height - covered - edges.top : 600
    // A phone on its side has room for little more than one field and the buttons.
    readonly property bool isTight: covered > 0 && free < 300

    parent: T.Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? Math.max(edges.top + 8, (parent.height - covered - height) / 2) : 0
    width: Math.min(560, parent ? parent.width - 24 : 560)
    height: Math.min(topHeight + column.height + footHeight + 2 * padding, 
        parent ? Math.min(parent.height - (parent.height > 700 ? 130 : 48), free - 16) : 600)
    padding: isTight ? 10 : width < 450 ? 18 : 22
    modal: true
    focus: true
    closePolicy: closeText !== "" ? Popup.CloseOnEscape | Popup.CloseOnPressOutside : Popup.CloseOnEscape

    onAboutToShow: list.contentY = 0

    background: Rectangle { radius: 24; color: Theme.back; border.color: Theme.line }
    T.Overlay.modal: Rectangle { color: "#a80d0a14" }

    contentItem: Item {
        Item {
            id: top
            visible: sheet.title !== "" && (!sheet.isTight || sheet.closeText !== "")
            width: sheet.inside
            height: Math.max(sheet.closeText !== "" ? 44 : 0, name.height)
            Words {
                id: name
                anchors { left: parent.left; right: out.visible ? out.left : parent.right; rightMargin: out.visible ? 10 : 0; verticalCenter: parent.verticalCenter }
                text: sheet.title
                font { pixelSize: 22; weight: Font.ExtraBold }
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            PushButton {
                id: out
                visible: sheet.closeText !== ""
                anchors.right: parent.right
                height: 44
                text: sheet.closeText
                onClicked: sheet.close()
            }
        }
        Flickable {
            id: list
            y: sheet.topHeight
            width: sheet.inside
            height: parent.height - y - sheet.footHeight
            clip: true
            contentHeight: column.height
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            Column {
                id: column
                width: sheet.inside
                spacing: 14
            }
        }
        Flow {
            id: buttons
            anchors.bottom: parent.bottom
            width: sheet.inside
            layoutDirection: Qt.RightToLeft
            spacing: 8
        }
    }
}
