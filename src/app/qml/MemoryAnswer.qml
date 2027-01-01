// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// The one answer that counts something from memory. It never looks like the other answers.
Column {
    id: panel

    readonly property var answer: App.memory.answer

    spacing: 10

    MemoryTag {
        text: panel.answer.verdict ?? ""
        ink: Theme.focus
    }
    Words {
        text: panel.answer.sentence ?? ""
        font { pixelSize: 28; weight: Font.ExtraBold }
        lineHeight: 1.05
        Accessible.role: Accessible.AlertMessage
        Accessible.name: (panel.answer.verdict ?? "") + ". " + text
    }
    Words { text: panel.answer.more ?? "" }
    Words {
        visible: (panel.answer.groups ?? []).length > 0
        text: panel.answer.groupsTitle ?? ""
        font { pixelSize: 17; weight: Font.Bold }
        topPadding: 10
    }
    Repeater {
        model: panel.answer.groups ?? []
        GroupBar { fromMiddle: panel.answer.fromMiddle ?? false }
    }
    Words {
        visible: text !== ""
        quiet: true
        font.pixelSize: 14
        text: panel.answer.groupsNote ?? ""
    }
    Words {
        visible: text !== ""
        quiet: true
        text: panel.answer.rest ?? ""
    }
    PushButton {
        text: qsTr("Stop counting it")
        onClicked: App.memory.stopCounting()
    }
    Words {
        quiet: true
        text: qsTr("It counts in this answer only, and goes back to background when you leave it.")
    }
}
