// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The three ways to do something with the data.
Grid {
    id: actions

    width: parent.width
    columns: width < 520 ? 1 : 3
    spacing: 10
    topPadding: 6
    readonly property real each: (width - (columns - 1) * spacing) / columns
    PushButton {
        look: "main"
        width: actions.each
        text: qsTr("Log a new entry")
        onClicked: App.showLog()
    }
    PushButton {
        width: actions.each
        height: 54
        text: qsTr("Import data")
        onClicked: App.showImport()
    }
    PushButton {
        width: actions.each
        height: 54
        text: qsTr("Manage data")
        onClicked: App.editData()
    }
}
