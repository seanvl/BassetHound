// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One line at the bottom of the chart that says what an import brought in.
Rectangle {
    id: notice

    readonly property bool isNarrow: width < 520
    signal answersWanted()

    visible: App.wizard.isNews
    height: Math.max(48, said.height + 12)
    radius: 12
    color: Theme.soft

    Words {
        id: said
        anchors { left: parent.left; leftMargin: 16; right: answers.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
        text: App.wizard.summary
        font { pixelSize: notice.isNarrow ? 15 : 16; weight: Font.DemiBold }
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    PushButton {
        id: answers
        anchors { right: close.left; verticalCenter: parent.verticalCenter }
        height: 44
        look: "link"
        underlined: false
        ink: Theme.ink
        leftPadding: 12
        text: qsTr("See answers")
        onClicked: notice.answersWanted()
    }
    PushButton {
        id: close
        anchors { right: parent.right; rightMargin: 2; verticalCenter: parent.verticalCenter }
        width: 44
        height: 44
        look: "link"
        underlined: false
        ink: Theme.ink
        leftPadding: 14
        text: "\u2715"
        Accessible.name: qsTr("Close. Your answers stay under More.")
        onClicked: App.wizard.closeNews()
    }
}
