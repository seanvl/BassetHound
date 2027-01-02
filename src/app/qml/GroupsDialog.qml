// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Puts the seven levels of mood into groups of the user's own.
Sheet {
    id: dialog
    title: qsTr("Group my moods")

    Words {
        quiet: true
        text: qsTr("Split or join the levels, and give each group a name of your own. Your records stay as they are.")
    }
    GroupsEditor {}

    footer: [
        PushButton {
            look: "main"
            height: 46
            font.pixelSize: 16
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Use these groups")
            onClicked: {
                if (App.groups.save())
                    dialog.close()
            }
        },
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Cancel")
            onClicked: dialog.close()
        }
    ]
}
