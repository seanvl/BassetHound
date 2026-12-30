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

    readonly property color ink: look === "main" ? Theme.upText
        : chosen ? Theme.back : look === "link" ? Theme.muted : Theme.ink

    implicitHeight: look === "main" ? 54 : 46
    leftPadding: look === "link" ? 0 : 18
    rightPadding: leftPadding
    font { pixelSize: look === "main" ? 18 : 16; weight: look === "main" ? Font.ExtraBold : Font.DemiBold }
    opacity: enabled ? 1 : 0.45

    contentItem: Text {
        text: button.text
        color: button.ink
        font.pixelSize: button.font.pixelSize
        font.weight: button.font.weight
        font.underline: button.look === "link"
        horizontalAlignment: button.look === "link" ? Text.AlignLeft : Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: 14
        color: button.look === "main" ? Theme.up : button.chosen ? Theme.ink
            : button.hovered && button.look !== "link" ? Theme.soft : "transparent"
        border.width: button.visualFocus ? 3 : button.look === "plain" ? 1.5 : 0
        border.color: button.visualFocus ? Theme.focus : button.chosen ? Theme.ink : Theme.line
    }
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
}
