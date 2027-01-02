// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A few choices next to each other, of which one is always chosen.
Rectangle {
    id: segments

    property var options: [] // of key and text
    property var current
    property real side: 14 // the space beside each text
    property int size: 16
    signal chosen(var key)

    property real atLeast: 0 // how wide to be when the texts need less
    readonly property real needed: options.reduce((sum, option) => sum + wide(option.text), 0)
    readonly property real spare: Math.max(0, atLeast - needed) / Math.max(1, options.length)

    implicitWidth: Math.max(atLeast, needed)
    implicitHeight: 44
    radius: 13
    color: "transparent"
    border { width: 1.5; color: Theme.line }

    function wide(text) {
        // Reading the font here makes the width follow it.
        return metrics.font.pixelSize > 0 ? Math.ceil(metrics.advanceWidth(text)) + 2 * side : 0
    }

    FontMetrics {
        id: metrics
        font { pixelSize: segments.size; weight: Font.DemiBold }
    }
    Row {
        Repeater {
            model: segments.options
            AbstractButton {
                id: option
                required property var modelData
                readonly property bool isChosen: segments.current === modelData.key
                width: segments.wide(modelData.text) + segments.spare
                height: segments.height
                text: modelData.text
                Accessible.role: Accessible.RadioButton
                Accessible.name: text
                Accessible.checkable: true
                Accessible.checked: isChosen
                onClicked: if (!isChosen) segments.chosen(modelData.key)
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                background: Rectangle {
                    radius: segments.radius
                    color: option.isChosen ? Theme.ink : option.hovered ? Theme.soft : "transparent"
                    border { width: option.visualFocus ? 3 : 0; color: Theme.focus }
                }
                contentItem: Text {
                    text: option.text
                    color: option.isChosen ? Theme.back : Theme.ink
                    font { pixelSize: segments.size; weight: Font.DemiBold }
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
