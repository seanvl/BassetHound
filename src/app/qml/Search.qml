// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Where to type a part of a name, to find it in a long list.
TextField {
    id: search

    // What is found shows below it, so a keyboard moves it to the top of the page.
    readonly property bool findsBelow: true

    height: 46
    leftPadding: 16
    rightPadding: clear.visible ? 48 : 16
    font.pixelSize: 16
    color: Theme.ink
    placeholderTextColor: Theme.muted
    selectionColor: Theme.focus
    selectedTextColor: "#ffffff"
    maximumLength: 60
    inputMethodHints: Qt.ImhNoPredictiveText
    Accessible.name: placeholderText
    background: Rectangle {
        radius: 12
        color: Theme.back
        border { width: search.activeFocus ? 2 : 1; color: search.activeFocus ? Theme.focus : Theme.line }
    }
    PushButton {
        id: clear
        visible: search.text !== ""
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        width: 44
        height: 44
        look: "link"
        underlined: false
        leftPadding: 14
        text: "\u2715"
        Accessible.name: qsTr("Clear")
        onClicked: {
            search.clear()
            search.textEdited()
        }
    }
}
