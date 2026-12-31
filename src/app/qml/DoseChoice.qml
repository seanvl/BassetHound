// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Whether a medication with several doses is shown as one, or each dose apart. The app never
// picks for the user.
Column {
    id: choice

    property string name
    property int current: -1 // 0 is together, 1 is by dose, and -1 is not chosen yet
    signal chosen(bool byDose)

    spacing: 8
    bottomPadding: 6

    Words {
        text: qsTr("How should %1 be shown?").arg(choice.name)
        font { pixelSize: 17; weight: Font.Bold }
    }
    Flow {
        width: parent.width
        spacing: 8
        PushButton {
            text: qsTr("Keep together")
            chosen: choice.current === 0
            onClicked: choice.chosen(false)
        }
        PushButton {
            text: qsTr("Separate by dose")
            chosen: choice.current === 1
            onClicked: choice.chosen(true)
        }
    }
}
