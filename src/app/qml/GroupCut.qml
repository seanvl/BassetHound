// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Splits a group of moods here, or joins the two around it. The arrows point apart for
// splitting and together for joining, so that the two are never mixed up.
AbstractButton {
    id: cut

    property bool joins: false

    implicitWidth: row.width + 28
    implicitHeight: 44
    text: joins ? qsTr("Join these two groups") : qsTr("Split here")
    Accessible.role: Accessible.Button
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Canvas {
                id: icon
                width: 22
                height: 22
                anchors.verticalCenter: parent.verticalCenter
                property color ink: Theme.ink
                onInkChanged: requestPaint()
                onPaint: {
                    const pen = getContext("2d")
                    pen.reset()
                    pen.strokeStyle = ink
                    pen.lineWidth = 2
                    pen.lineCap = "round"
                    pen.lineJoin = "round"
                    pen.moveTo(2, 11)
                    pen.lineTo(20, 11)
                    // Where each arrow starts, and where its point is.
                    for (const [from, to] of cut.joins ? [[1.5, 8], [20.5, 14]] : [[8, 1.5], [14, 20.5]]) {
                        const back = from < to ? -3 : 3
                        pen.moveTo(11, from)
                        pen.lineTo(11, to)
                        pen.moveTo(8, to + back)
                        pen.lineTo(11, to)
                        pen.lineTo(14, to + back)
                    }
                    pen.stroke()
                }
            }
            Words {
                width: implicitWidth
                anchors.verticalCenter: parent.verticalCenter
                text: cut.text
                font { pixelSize: 15; weight: Font.DemiBold }
            }
        }
    }
    background: Rectangle {
        radius: 12
        color: cut.hovered ? Theme.soft : "transparent"
        border { width: cut.visualFocus ? 3 : cut.joins ? 1.5 : 0; color: cut.visualFocus ? Theme.focus : Theme.line }
    }
}
