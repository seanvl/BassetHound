// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A box to tick, with its words.
CheckBox {
    id: tick

    width: Math.min(implicitWidth, parent ? parent.width : implicitWidth)
    height: Math.max(46, words.implicitHeight + 8)
    padding: 0
    spacing: 10
    font.pixelSize: 16
    indicator: Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: 26
        height: 26
        radius: 8
        color: tick.checked ? Theme.ink : Theme.back
        border { width: tick.visualFocus ? 3 : 1.5; color: tick.visualFocus ? Theme.focus : tick.checked ? Theme.ink : Theme.muted }
        Text {
            anchors.centerIn: parent
            visible: tick.checked
            text: "\u2713"
            color: Theme.back
            font { pixelSize: 17; weight: Font.ExtraBold }
        }
    }
    contentItem: Text {
        id: words
        leftPadding: 26 + tick.spacing
        text: tick.text
        color: Theme.ink
        font: tick.font
        wrapMode: Text.WordWrap
        verticalAlignment: Text.AlignVCenter
    }
}
