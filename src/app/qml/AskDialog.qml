// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Asks before something is taken away.
Sheet {
    id: ask

    property alias heading: title.text
    property alias body: words.text
    property alias action: agree.text
    property alias refusal: keep.text
    signal agreed()

    Words {
        id: title
        font { pixelSize: 24; weight: Font.ExtraBold }
    }
    Words { id: words }
    PushButton {
        id: keep
        text: qsTr("Keep it")
        width: parent.width
        chosen: true
        focus: true
        onClicked: ask.close()
    }
    PushButton {
        id: agree
        width: parent.width
        onClicked: {
            ask.close()
            ask.agreed()
        }
    }
}
