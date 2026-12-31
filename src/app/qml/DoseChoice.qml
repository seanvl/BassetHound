// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Whether the chart shows a medication with several doses as one, or each dose apart. The
// answer always has both.
Column {
    id: choice

    property string name
    property int current: 0 // 1 is each dose apart
    signal chosen(bool byDose)

    spacing: 8
    bottomPadding: 6

    Words {
        text: qsTr("What should the chart show for %1?").arg(choice.name)
        font { pixelSize: 17; weight: Font.Bold }
    }
    Flow {
        width: parent.width
        spacing: 8
        PushButton {
            text: qsTr("Taken or not taken")
            chosen: choice.current === 0
            onClicked: choice.chosen(false)
        }
        PushButton {
            text: qsTr("Each dose")
            chosen: choice.current === 1
            onClicked: choice.chosen(true)
        }
    }
}
