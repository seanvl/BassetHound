// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// Says that something is from memory, wherever it shows up.
Item {
    id: tag

    property string text: qsTr("From memory")
    property color ink: Theme.muted

    implicitWidth: words.implicitWidth + 16
    implicitHeight: words.implicitHeight + 6
    width: Math.min(implicitWidth, parent ? parent.width : implicitWidth)
    height: implicitHeight

    Stripes {
        anchors.fill: parent
        striped: false
        ink: tag.ink
    }
    Text {
        id: words
        anchors.centerIn: parent
        width: Math.min(implicitWidth, parent.width - 16)
        text: tag.text
        color: Theme.ink
        font { pixelSize: 13; weight: Font.Bold }
        elide: Text.ElideRight
    }
}
