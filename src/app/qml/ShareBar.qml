// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// How many of some days were a yes for the measure, and how many a no.
Item {
    id: bar

    property real share: 0
    readonly property real apart: share > 0 && share < 1 ? 2 : 0

    Rectangle {
        visible: bar.share > 0
        width: (bar.width - bar.apart) * bar.share
        height: bar.height
        radius: Math.min(5, width / 3)
        color: Theme.up
    }
    Rectangle {
        visible: bar.share < 1
        anchors.right: parent.right
        width: (bar.width - bar.apart) * (1 - bar.share)
        height: bar.height
        radius: Math.min(5, width / 3)
        color: Theme.down
    }
}
