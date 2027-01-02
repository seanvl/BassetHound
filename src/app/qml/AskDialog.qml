// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Asks before something is taken away.
Sheet {
    id: ask

    property alias heading: ask.title
    property alias body: words.text
    property alias action: agree.text
    property alias refusal: keep.text
    signal agreed()

    Words { id: words }

    footer: [
        PushButton {
            id: keep
            text: qsTr("Keep it")
            width: Math.min(implicitWidth, parent.width)
            chosen: true
            focus: true
            onClicked: ask.close()
        },
        PushButton {
            id: agree
            width: Math.min(implicitWidth, parent.width)
            onClicked: {
                ask.close()
                ask.agreed()
            }
        }
    ]
}
