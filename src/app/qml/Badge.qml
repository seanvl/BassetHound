// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// A small dark label, such as "New".
Rectangle {
    property alias text: words.text

    width: words.implicitWidth + 14
    height: 19
    radius: 6
    color: Theme.ink
    Text {
        id: words
        anchors.centerIn: parent
        color: Theme.back
        font { pixelSize: 12; weight: Font.DemiBold }
    }
}
