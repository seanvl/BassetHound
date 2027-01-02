// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// A box that is ticked or not, as it looks. What it belongs to takes the taps.
Rectangle {
    id: box

    property bool on: false
    property bool isRound: false // for one of several

    width: 26
    height: 26
    radius: isRound ? 13 : 8
    color: on && !isRound ? Theme.ink : "transparent"
    border { width: on && isRound ? 8 : 2; color: on ? Theme.ink : Theme.muted }
    Text {
        anchors.centerIn: parent
        visible: box.on && !box.isRound
        text: "\u2713"
        color: Theme.back
        font { pixelSize: 17; weight: Font.Bold }
    }
}
