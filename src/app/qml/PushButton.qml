// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

Button {
    id: button

    // "main" is the one thing to do next, "plain" is anything else, and "link"
    // is quieter still.
    property string look: "plain"
    property bool chosen: false
    property bool underlined: true // for the "link" look
    property string hint: "" // a quieter second line
    property string badge: "" // a small label after the text

    property color ink: look === "main" ? Theme.upText
        : chosen ? Theme.back : look === "link" ? Theme.muted : Theme.ink

    implicitHeight: hint !== "" ? 58 : look === "main" ? 54 : 46
    property color fill: "transparent" // for standing out on a colored panel
    topPadding: 0
    bottomPadding: 0
    leftPadding: look === "link" ? 0 : 18
    rightPadding: leftPadding
    font { pixelSize: look === "main" ? 18 : 16; weight: look === "main" ? Font.ExtraBold : Font.DemiBold }
    opacity: enabled ? 1 : 0.45

    contentItem: Item {
        implicitWidth: Math.max(label.implicitWidth, second.implicitWidth) + (mark.visible ? mark.width + 8 : 0)
        Text {
            id: label
            width: parent.width - (mark.visible ? mark.width + 8 : 0)
            y: (parent.height - height - (second.visible ? second.height : 0)) / 2
            text: button.text
            color: button.ink
            font.pixelSize: button.font.pixelSize
            font.weight: button.font.weight
            font.underline: button.look === "link" && button.underlined
            horizontalAlignment: button.look === "link" || button.hint !== "" ? Text.AlignLeft : Text.AlignHCenter
            elide: Text.ElideRight
        }
        Badge {
            id: mark
            visible: button.badge !== ""
            // Right after the text, also in a wide button.
            x: label.horizontalAlignment === Text.AlignHCenter
               ? Math.min(parent.width - width, (label.width + label.contentWidth) / 2 + 8) : parent.width - width
            anchors.verticalCenter: parent.verticalCenter
            text: button.badge
        }
        Text {
            id: second
            anchors.top: label.bottom
            visible: button.hint !== ""
            width: parent.width
            text: button.hint
            color: button.chosen ? Theme.line : Theme.muted
            font.pixelSize: 13
            elide: Text.ElideRight
        }
    }
    background: Rectangle {
        radius: 14
        color: button.look === "main" ? Theme.up : button.chosen ? Theme.ink
            : button.hovered && button.look !== "link" ? Theme.soft : button.fill
        border.width: button.visualFocus ? 3 : button.look === "plain" ? 1.5 : 0
        border.color: button.visualFocus ? Theme.focus : button.chosen ? Theme.ink : Theme.line
    }
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
}
