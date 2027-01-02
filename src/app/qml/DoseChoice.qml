// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// How a medication with several doses is shown. All together is the usual one, and the app
// remembers the choice.
Column {
    id: choice

    property string name
    property bool byDose: false // each dose apart
    signal chosen(bool byDose)

    spacing: 6

    Words {
        quiet: true
        text: qsTr("What should the chart show for %1?").arg(choice.name)
        font.pixelSize: 15
    }
    Segments {
        options: [{key: false, text: qsTr("Taken or not taken")}, {key: true, text: qsTr("Each dose")}]
        current: choice.byDose
        onChosen: byDose => choice.chosen(byDose)
    }
}
