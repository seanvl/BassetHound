// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// A labeled box for text of any length. It grows with what is typed.
Column {
    id: field

    property alias label: caption.text
    property alias text: input.text
    property alias placeholder: input.placeholderText

    spacing: 4

    Words {
        id: caption
        quiet: true
        font.pixelSize: 14
    }
    TextArea {
        id: input
        width: parent.width
        height: Math.max(84, implicitHeight)
        padding: 12
        font.pixelSize: 16
        color: Theme.ink
        placeholderTextColor: Theme.muted
        selectionColor: Theme.focus
        selectedTextColor: "#ffffff"
        wrapMode: TextEdit.Wrap
        textFormat: TextEdit.PlainText
        Accessible.name: field.label
        // Tab moves on, as it does in every other box.
        Keys.priority: Keys.BeforeItem
        Keys.onTabPressed: nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason)
        Keys.onBacktabPressed: nextItemInFocusChain(false).forceActiveFocus(Qt.BacktabFocusReason)
        background: Rectangle {
            radius: 12
            color: Theme.back
            border.width: input.activeFocus ? 2 : 1
            border.color: input.activeFocus ? Theme.focus : Theme.line
        }
    }
}
