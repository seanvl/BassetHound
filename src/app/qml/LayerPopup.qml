// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// The list of what can go on the chart, right below the button that opens it.
Popup {
    id: popup

    property real highest: 480
    property bool isAbove: false // for a button at the bottom of the screen
    signal wanted(var row)

    y: !parent ? 0 : isAbove ? -height - 10 : parent.height + 10
    x: !parent || isAbove ? 0 : parent.width - width
    width: 370
    height: Math.min(highest, content.y + rows.height + 14 + dots.height)
    margins: 8
    padding: 0
    focus: true
    // Pressing the button again closes it too, so the button is not "outside".
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    onClosed: App.layerList.search = ""

    background: Rectangle {
        radius: 20
        color: Theme.back
        border { width: 1.5; color: Theme.line }
        Rectangle { // points at the button
            visible: !popup.isAbove
            x: parent.width - 54
            y: -8
            width: 15
            height: 15
            rotation: 45
            color: Theme.back
            border { width: 1.5; color: Theme.line }
        }
        Rectangle {
            visible: !popup.isAbove
            x: parent.width - 62
            y: 1.5
            width: 32
            height: 12
            color: Theme.back
        }
    }
    contentItem: Item {
        Column {
            id: top // no focus on its own, which would bring up a phone's keyboard
            x: 16
            y: 14
            width: parent.width - 32
            spacing: 8
            Field {
                id: search
                width: parent.width
                label: qsTr("Find")
                placeholder: qsTr("Part of a name")
                text: App.layerList.search
                onEdited: text => App.layerList.search = text
            }
            Words {
                visible: text !== ""
                text: App.layerList.message
                font { pixelSize: 14; weight: Font.DemiBold }
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
        Flickable {
            id: content
            anchors { left: parent.left; right: parent.right; top: top.bottom; bottom: dots.top; margins: 2 }
            contentHeight: rows.height + 12
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            LayerRows {
                id: rows
                x: 14
                width: parent.width - 28
                onWanted: row => popup.wanted(row)
            }
        }
        // How the chart is drawn, so it stays in view below what is on it.
        LayerRow {
            id: dots
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 16; rightMargin: 16; bottomMargin: 4 }
            name: qsTr("Dots for exact values")
            on: App.showDots
            onClicked: App.showDots = !App.showDots
        }
    }
}
