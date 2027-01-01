// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The average of one group of days: its name, how many days, a bar and the value.
Item {
    id: row
    required property var modelData
    property bool fromMiddle: false // bars go left and right from the middle
    width: parent?.width ?? 0
    height: Math.max(label.height, value.height) + 6
    Accessible.role: Accessible.StaticText
    Accessible.name: modelData.name + ", " + modelData.days + ": " + modelData.value

    Column {
        id: label
        width: 112
        anchors.verticalCenter: parent.verticalCenter
        Words { text: row.modelData.name; font.pixelSize: 15; maximumLineCount: 2; elide: Text.ElideRight }
        Words { text: row.modelData.days; quiet: true; font.pixelSize: 13 }
    }
    Item {
        id: track
        x: 120
        width: row.width - 120 - 104
        height: parent.height
        readonly property real start: row.fromMiddle ? width / 2 : 0
        readonly property real size: Math.abs(row.modelData.share) * (row.fromMiddle ? width / 2 : width)
        Rectangle {
            x: row.modelData.share < 0 ? track.start - width : track.start
            width: track.size
            height: 18
            radius: 4
            anchors.verticalCenter: parent.verticalCenter
            visible: !(row.modelData.remembered ?? false)
            color: row.modelData.share < 0 ? Theme.down : Theme.up
        }
        Stripes { // from memory
            visible: row.modelData.remembered ?? false
            x: row.modelData.share < 0 ? track.start - width : track.start
            width: Math.max(4, track.size)
            height: 18
            anchors.verticalCenter: parent.verticalCenter
            ink: Theme.focus
        }
        Rectangle {
            x: track.start
            width: 1
            height: parent.height
            color: Theme.muted
        }
    }
    Words {
        id: value
        x: row.width - 96
        width: 96
        anchors.verticalCenter: parent.verticalCenter
        text: row.modelData.value
        font { pixelSize: 14; weight: Font.DemiBold }
    }
}
