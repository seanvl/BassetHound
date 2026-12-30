// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A labeled list to choose one thing from.
Column {
    id: choice

    property alias label: caption.text
    property var options: []
    property int current: -1
    signal chosen(int index)

    spacing: 4

    Words {
        id: caption
        quiet: true
        font.pixelSize: 14
    }
    ComboBox {
        id: box
        width: parent.width
        height: 46
        leftPadding: 12
        font.pixelSize: 16
        model: choice.options
        currentIndex: choice.current
        Accessible.name: choice.label
        onActivated: index => {
            choice.chosen(index)
            // Choosing replaced the binding, so put it back.
            currentIndex = Qt.binding(() => choice.current)
        }
        // The mouse wheel scrolls the page and never changes an answer.
        wheelEnabled: false

        contentItem: Text {
            text: box.displayText
            color: Theme.ink
            font: box.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Text {
            x: box.width - width - 14
            anchors.verticalCenter: parent.verticalCenter
            text: "\u25be"
            color: Theme.muted
            font.pixelSize: 18
        }
        background: Rectangle {
            radius: 12
            color: Theme.back
            border.width: box.visualFocus ? 2 : 1
            border.color: box.visualFocus ? Theme.focus : Theme.line
        }
        delegate: ItemDelegate {
            id: option
            required property int index
            required property var modelData
            width: box.width
            height: 46
            highlighted: box.highlightedIndex === index
            contentItem: Text {
                text: option.modelData
                color: Theme.ink
                font.pixelSize: 16
                font.weight: option.index === box.currentIndex ? Font.DemiBold : Font.Normal
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
            background: Rectangle { color: option.highlighted ? Theme.soft : "transparent"; radius: 8 }
        }
        popup: Popup {
            y: box.height + 4
            width: box.width
            height: Math.min(contentItem.implicitHeight + 8, 330)
            padding: 4
            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: box.popup.visible ? box.delegateModel : null
                currentIndex: box.highlightedIndex
                ScrollBar.vertical: ScrollBar {}
            }
            background: Rectangle { radius: 12; color: Theme.back; border.color: Theme.line }
        }
    }
}
