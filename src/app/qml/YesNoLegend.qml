// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The colors of the measure, and that there is more behind a group.
Item {
    id: legend

    property bool showsColors: true // false where they are next to the rows
    readonly property bool isNarrow: width < 460
    readonly property var row: App.yesNo.rows[0] ?? null

    height: Math.max(colors.height, hint.height)

    Flow {
        id: colors
        width: parent.width - (hint.visible ? hint.width + 12 : 0)
        spacing: legend.isNarrow ? 10 : 16
        Repeater {
            model: legend.row === null || !legend.showsColors ? [] : [[legend.row.yes, Theme.up], [legend.row.no, Theme.down]]
            Row {
                id: side
                required property var modelData
                spacing: 7
                Rectangle {
                    width: 14
                    height: 14
                    radius: 4
                    anchors.verticalCenter: parent.verticalCenter
                    color: side.modelData[1]
                }
                Words {
                    width: Math.min(implicitWidth, colors.width - 21)
                    text: side.modelData[0]
                    font { pixelSize: legend.isNarrow ? 14 : 15; weight: Font.DemiBold }
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    lineHeight: 1
                }
            }
        }
    }
    Words {
        id: hint
        visible: App.yesNo.mixes.length > 0
        anchors.right: parent.right
        width: Math.min(implicitWidth, parent.width / 2)
        quiet: true
        horizontalAlignment: Text.AlignRight
        text: legend.isNarrow ? qsTr("Tap one for its days") : qsTr("Tap a group to see its days")
        font.pixelSize: 14
    }
}
