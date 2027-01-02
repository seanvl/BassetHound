// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The averages of a few groups of days, with what they are above them.
Column {
    id: bars

    property string title
    property var groups: [] // as GroupBar wants them
    property string note
    property bool fromMiddle: false

    spacing: 4

    Words {
        visible: text !== ""
        text: bars.title
        font { pixelSize: 17; weight: Font.ExtraBold }
        bottomPadding: 4
    }
    Repeater {
        model: bars.groups
        GroupBar { fromMiddle: bars.fromMiddle }
    }
    Words {
        visible: text !== ""
        quiet: true
        font.pixelSize: 14
        topPadding: 4
        text: bars.note
    }
}
