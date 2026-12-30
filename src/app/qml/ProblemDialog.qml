// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Says what went wrong, where, and how to fix it.
Sheet {
    id: dialog

    readonly property var problem: App.problem
    property bool all: false

    visible: problem.title !== undefined
    onClosed: {
        all = false
        if (problem.title !== undefined)
            App.closeProblem()
    }

    Words {
        text: dialog.problem.title ?? ""
        font { pixelSize: 24; weight: Font.ExtraBold }
    }
    Words {
        visible: text !== ""
        text: dialog.problem.count ?? ""
    }
    Card {
        Words {
            visible: text !== ""
            text: dialog.problem.first ?? ""
            font { pixelSize: 18; weight: Font.Bold }
        }
        Words {
            visible: text !== ""
            text: dialog.problem.original ?? ""
            font { family: "monospace"; pixelSize: 15 }
        }
        Words { text: dialog.problem.text ?? "" }
    }
    PushButton {
        look: "link"
        visible: (dialog.problem.others ?? []).length > 0 && !dialog.all
        text: dialog.problem.othersTitle ?? ""
        width: parent.width
        onClicked: dialog.all = true
    }
    Repeater {
        model: dialog.all ? dialog.problem.others ?? [] : []
        Column {
            id: other
            required property var modelData
            width: parent.width
            spacing: 2
            Words {
                text: other.modelData.title
                font.weight: Font.DemiBold
            }
            Words {
                text: other.modelData.original
                quiet: true
                font { family: "monospace"; pixelSize: 14 }
            }
        }
    }
    PushButton {
        visible: dialog.problem.canAdjust === true
        text: qsTr("Change how a column is read")
        width: parent.width
        onClicked: App.adjustColumns()
    }
    PushButton {
        text: qsTr("Close")
        chosen: true
        focus: true
        width: parent.width
        onClicked: App.closeProblem()
    }
}
