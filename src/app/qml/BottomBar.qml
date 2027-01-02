// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The main button and the way out of a long Page, always in sight.
Rectangle {
    id: bar

    required property Page page
    property string action
    property string cancel: qsTr("Cancel")
    property bool canAct: true

    signal agreed
    signal cancelled

    parent: page
    visible: false
    anchors { left: parent?.left; right: parent?.right; bottom: parent?.bottom }
    height: 74 + page.bottomEdge
    color: Theme.back
    Rectangle { width: parent.width; height: 1; color: Theme.line }
    Item {
        x: (parent.width - width) / 2
        y: 12
        width: Math.min(bar.page.widest, parent.width - 2 * bar.page.margin)
        height: 50
        PushButton {
            id: out
            height: 50
            text: bar.cancel
            onClicked: bar.cancelled()
        }
        PushButton {
            anchors.right: parent.right
            look: "main"
            height: 50
            width: bar.page.width < 700 ? parent.width - out.width - 10 : Math.max(160, implicitWidth)
            enabled: bar.canAct
            text: bar.action
            onClicked: bar.agreed()
        }
    }
}
