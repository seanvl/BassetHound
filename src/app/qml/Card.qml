// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// A soft box that groups a question and its answers.
Rectangle {
    default property alias content: column.data

    width: parent ? parent.width : 0
    height: column.height + 40
    radius: 20
    color: Theme.soft

    Column {
        id: column
        x: 20
        y: 20
        width: parent.width - 40
        spacing: 10
    }
}
