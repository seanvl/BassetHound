// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A page that scrolls, with its content in one centered column.
Flickable {
    id: page

    default property alias content: column.data
    property real widest: 760
    property real bottomEdge: 0
    property real covered: 0 // how much a bar at the bottom covers
    property real aside: 0 // and a panel on the right
    readonly property real margin: Math.max(16, Math.min(32, width * 0.03))

    contentHeight: column.height + 2 * margin + bottomEdge + covered
    flickableDirection: Flickable.VerticalFlick
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.vertical: ScrollBar {}

    Column {
        id: column
        width: Math.min(page.widest, page.width - page.aside - 2 * page.margin)
        x: (page.width - page.aside - width) / 2
        y: page.margin
        spacing: 14
    }
}
