// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import BassetHound

// The box that dialogs appear in.
Popup {
    id: sheet

    default property alias content: column.data

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent ? parent.width - 24 : 560)
    height: Math.min(column.height + 48, parent ? parent.height - 130 : 600)
    padding: 24
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape

    background: Rectangle { radius: 24; color: Theme.back; border.color: Theme.line }
    T.Overlay.modal: Rectangle { color: "#a80d0a14" }

    contentItem: Flickable {
        clip: true
        contentHeight: column.height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Column {
            id: column
            width: parent.width
            spacing: 14
        }
    }
}
