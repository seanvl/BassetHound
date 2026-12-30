// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The way back to the projects, and which of the three stages this is.
Column {
    id: bar

    property int stage: 0

    width: parent.width
    spacing: 6

    PushButton {
        look: "link"
        text: "\u2039 " + App.projectName
        Accessible.name: qsTr("Back to projects. This project is %1.").arg(App.projectName)
        width: Math.min(implicitWidth, bar.width)
        onClicked: App.showProjects()
    }
    Row {
        width: parent.width
        spacing: 6
        Repeater {
            model: [qsTr("Import"), qsTr("Tidy up"), qsTr("Chart")]
            Column {
                required property int index
                required property string modelData
                width: (bar.width - 12) / 3
                spacing: 6
                Rectangle {
                    width: parent.width
                    height: 5
                    radius: 2
                    color: parent.index === bar.stage ? Theme.up
                        : parent.index < bar.stage ? Theme.ink : Theme.line
                }
                Words {
                    text: parent.modelData
                    quiet: parent.index !== bar.stage
                    font { pixelSize: 15; weight: Font.DemiBold }
                }
            }
        }
    }
}
