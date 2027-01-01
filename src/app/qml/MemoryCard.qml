// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// What is from memory, on the screen for managing data.
Card {
    Words {
        text: qsTr("From memory")
        font { pixelSize: 21; weight: Font.ExtraBold }
    }
    Words {
        quiet: true
        text: qsTr("Things you remember but didn't record. They are background only, in every project that shows them.")
    }
    Column {
        width: parent.width
        Repeater {
            model: App.memory.items
            PushButton {
                required property var modelData
                width: parent.width
                look: "link"
                underlined: false
                ink: Theme.ink
                text: modelData.text
                hint: modelData.dates + (modelData.onlyHere ? "  \u00b7  " + qsTr("Only in this project") : "")
                      + (modelData.shown ? "" : "  \u00b7  " + qsTr("Hidden from the chart"))
                onClicked: App.memory.show(modelData.key, "tidy")
                Rectangle { width: parent.width; height: 1; color: Theme.line }
            }
        }
    }
    PushButton {
        text: qsTr("Add something from memory")
        width: Math.min(implicitWidth, parent.width)
        onClicked: App.memory.add("tidy")
    }
}
