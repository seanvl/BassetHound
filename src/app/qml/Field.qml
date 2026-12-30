// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A labeled text box, with any problem shown right below it.
Column {
    id: field

    property alias label: caption.text
    property alias text: input.text
    property alias placeholder: input.placeholderText
    property alias hints: input.inputMethodHints
    property alias input: input
    property string error: ""
    signal edited(string text)
    signal accepted()

    spacing: 4

    Words {
        id: caption
        quiet: true
        font.pixelSize: 14
    }
    TextField {
        id: input
        width: parent.width
        height: 46
        leftPadding: 12
        rightPadding: 12
        font.pixelSize: 16
        color: Theme.ink
        placeholderTextColor: Theme.muted
        selectionColor: Theme.focus
        selectedTextColor: "#ffffff"
        maximumLength: 60
        Accessible.name: field.label
        Accessible.description: field.error
        background: Rectangle {
            radius: 12
            color: Theme.back
            border.width: input.activeFocus || field.error !== "" ? 2 : 1
            border.color: field.error !== "" ? Theme.error : input.activeFocus ? Theme.focus : Theme.line
        }
        onTextEdited: field.edited(text)
        onAccepted: field.accepted()
    }
    ErrorText { text: field.error }
}
