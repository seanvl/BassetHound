// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// A switch, as it looks. What it belongs to takes the taps.
Rectangle {
    id: knob

    property bool on: false

    width: 44
    height: 26
    radius: 13
    color: on ? Theme.layer : Theme.off
    Rectangle {
        x: knob.on ? parent.width - width - 3 : 3
        y: 3
        width: 20
        height: 20
        radius: 10
        color: "#ffffff"
    }
}
