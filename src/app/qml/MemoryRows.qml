// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// What is from memory, under the chart and apart from it. Each one has a striped band on the
// dates of the chart, if the chart is in order of date.
Column {
    id: rows

    property real plotLeft: 0 // where the first day of the chart is
    property real selectedAt: -1 // the day that is selected there, or -1
    readonly property var shown: App.memory.items.filter(item => item.shown)

    visible: shown.length > 0
    topPadding: 4

    Rectangle { width: parent.width; height: 1; color: Theme.line }
    Words {
        quiet: true
        topPadding: 10
        bottomPadding: 4
        font { pixelSize: 14; weight: Font.DemiBold }
        text: App.memory.counting === "" ? qsTr("Background only. Tap one to see or change it.")
                                         : qsTr("One is counted in this answer. The rest are background only.")
    }
    Repeater {
        model: rows.shown
        AbstractButton {
            id: row
            required property var modelData
            readonly property bool counted: App.memory.counting === modelData.key
            // Naming what the place depends on makes it follow every change.
            readonly property var place: {
                App.memory.days
                App.asYesNo
                App.yesNo.grouped
                return App.memory.place(modelData.key)
            }
            readonly property bool hasBand: place.width !== undefined
            width: rows.width
            height: Math.max(46, title.height + (track.visible ? track.height + 6 : 0) + 14)
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("From memory: %1, %2").arg(modelData.text).arg(modelData.dates)
            onClicked: App.memory.show(modelData.key, "chart")
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            background: Rectangle {
                radius: 8
                color: row.hovered ? Theme.soft : "transparent"
                border { width: row.visualFocus ? 3 : 0; color: Theme.focus }
            }
            contentItem: Item {
                Column {
                    id: title
                    y: 7
                    width: parent.width
                    spacing: 2
                    Flow {
                        width: parent.width
                        spacing: 8
                        Words {
                            width: Math.min(implicitWidth, parent.width)
                            text: row.modelData.text
                            font { pixelSize: 15; weight: Font.DemiBold }
                        }
                        MemoryTag {
                            text: row.counted ? qsTr("From memory, counted now") : qsTr("From memory")
                            ink: row.counted ? Theme.focus : Theme.muted
                        }
                    }
                    Words {
                        visible: !row.hasBand
                        quiet: true
                        font.pixelSize: 14
                        text: row.place.outside ?? row.modelData.dates
                    }
                }
                Item {
                    id: track
                    visible: row.hasBand
                    x: rows.plotLeft
                    y: title.y + title.height + 5
                    width: rows.width - x - 4
                    height: 20
                    Rectangle { y: parent.height - 1; width: parent.width; height: 1; color: Theme.line }
                    Stripes {
                        readonly property real wanted: (row.place.width ?? 0) * track.width
                        width: Math.max(8, wanted)
                        x: Math.min((row.place.left ?? 0) * track.width, track.width - width)
                        height: 18
                        ink: row.counted ? Theme.focus : Theme.muted
                    }
                    Rectangle {
                        visible: rows.selectedAt >= 0
                        x: rows.selectedAt - rows.plotLeft
                        width: 1
                        height: parent.height
                        color: Theme.ink
                    }
                }
            }
        }
    }
}
