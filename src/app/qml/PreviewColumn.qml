// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One column of a file: its name, and what its first rows hold. It can be a
// choice between columns, or only there to help recognize the rows.
AbstractButton {
    id: column

    readonly property var nothing: ({ name: "", values: [], blank: 0 })
    property var shown: nothing // name, values and blank
    property bool canChoose: false
    property bool chosen: false

    readonly property color ink: chosen ? Theme.back : canChoose ? Theme.ink : Theme.muted

    enabled: canChoose
    padding: 14
    width: Math.min(220, implicitWidth)
    // As tall as the tallest one next to it.
    height: parent ? Math.max(implicitHeight, parent.childrenRect.height) : implicitHeight
    Accessible.role: canChoose ? Accessible.RadioButton : Accessible.StaticText
    Accessible.name: shown.name
    Accessible.description: shown.values.join(", ")
    Accessible.checked: chosen
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    contentItem: Column {
        spacing: 6
        Row {
            spacing: 8
            height: 24
            Rectangle { // the mark of a choice
                visible: column.canChoose
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 18
                radius: 9
                color: "transparent"
                border { width: 2; color: column.ink }
                Rectangle {
                    visible: column.chosen
                    anchors.centerIn: parent
                    width: 8
                    height: 8
                    radius: 4
                    color: column.ink
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, column.canChoose ? 166 : 192)
                text: column.shown.name
                color: column.ink
                font { pixelSize: column.canChoose ? 18 : 15; weight: Font.Bold }
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }
        Repeater {
            model: column.shown.values
            Text {
                required property string modelData
                width: Math.min(implicitWidth, 192)
                height: 20
                text: modelData === "" ? qsTr("(blank)") : modelData
                color: column.ink
                font { pixelSize: 15; italic: modelData === "" }
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }
        Text {
            visible: column.canChoose && column.shown.blank > 0
            text: column.shown.blank === 1 ? qsTr("1 row is blank")
                                            : qsTr("%1 rows are blank").arg(column.shown.blank)
            color: column.chosen ? Theme.back : Theme.error
            font { pixelSize: 13; weight: Font.DemiBold }
        }
    }
    background: Rectangle {
        radius: 14
        color: column.chosen ? Theme.ink : column.canChoose ? Theme.back : "transparent"
        border.width: column.visualFocus ? 3 : column.canChoose ? 1.5 : 0
        border.color: column.visualFocus ? Theme.focus : column.chosen ? Theme.ink : Theme.dateLine
    }
}
