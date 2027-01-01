// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Whether the moods the user logs here are saved in Apple Health too. Nothing is, until they
// turn this on.
Column {
    id: saving

    spacing: 4

    Tick {
        id: tick
        enabled: !App.healthSaver.asking
        text: qsTr("Save moods I log here in Apple Health too")
        checked: App.healthSaver.on
        onToggled: {
            App.healthSaver.setOn(checked)
            checked = Qt.binding(() => App.healthSaver.on) // the device may not allow it
        }
    }
    Words {
        quiet: true
        font.pixelSize: 14
        text: App.healthSaver.on
            ? qsTr("This counts for moods you log from now on. If you correct or delete one here, it changes there too.")
            : qsTr("Your device asks whether you allow it. The seven levels are saved evenly from -1, Very Unpleasant, "
                 + "to 1, Very Pleasant.")
    }
    Words {
        quiet: true
        font.pixelSize: 14
        text: qsTr("These moods then leave this app. Health may sync them through iCloud, and apps you allow in "
                 + "Health can read them.")
    }
    ErrorText { text: App.healthSaver.problem }
}
