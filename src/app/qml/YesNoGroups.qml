// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// The groups of alike days below each other, for a narrow screen or for many of them. Each
// starts with the main measure, and what the days have in common is below that, as on the chart.
Column {
    id: groups

    // The names stand beside each other where the longest fits, in the same place in every group.
    readonly property int sideCount: App.yesNo.mixes.length > 0 ? App.yesNo.mixes[0].sides.length : 0
    readonly property real longest: App.yesNo.mixes.reduce((most, mix) =>
        mix.sides.reduce((most, side) => Math.max(most, metrics.advanceWidth(side.name)), most), 0) + 24
    readonly property int sideColumns: {
        for (let count = Math.min(4, sideCount); count > 1; --count) {
            if (sideCount % count === 0 && (width - (count - 1) * 10) / count >= longest)
                return count
        }
        return 1
    }

    FontMetrics {
        id: metrics
        font { pixelSize: 15; weight: Font.Bold }
    }

    Repeater {
        model: App.yesNo.mixes
        Column {
            id: group
            required property int index
            required property var modelData
            readonly property bool isPicked: App.yesNo.pickedMix === index
            width: groups.width
            AbstractButton {
                id: button
                width: parent.width
                height: inside.height + 21
                Accessible.role: Accessible.Button
                Accessible.name: group.modelData.name + ": " + group.modelData.text
                onClicked: App.yesNo.pickMix(group.index)
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                background: Rectangle {
                    color: button.hovered || group.isPicked ? Theme.soft : "transparent"
                    border { width: button.visualFocus ? 3 : 0; color: Theme.focus }
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                }
                contentItem: Item {
                    Column {
                        id: inside
                        y: 10
                        width: parent.width
                        spacing: 6
                        Item {
                            width: parent.width
                            height: Math.max(share.height, count.height)
                            Words {
                                id: share
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - count.width - 10
                                text: group.modelData.percent
                                font { pixelSize: 18; weight: Font.ExtraBold }
                            }
                            Words {
                                id: count
                                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                width: implicitWidth
                                quiet: true
                                text: group.modelData.days
                                wrapMode: Text.NoWrap
                                font.pixelSize: 14
                            }
                        }
                        ShareBar {
                            width: parent.width
                            height: 24
                            share: group.modelData.share
                        }
                        Words {
                            visible: group.modelData.sides.length === 0
                            text: group.modelData.name
                            font { pixelSize: 15; weight: Font.Bold }
                        }
                        Grid {
                            id: names
                            visible: group.modelData.sides.length > 0
                            width: parent.width
                            columns: groups.sideColumns
                            columnSpacing: 10
                            rowSpacing: 4
                            Repeater {
                                model: group.modelData.sides
                                Row {
                                    id: side
                                    required property var modelData
                                    width: (names.width - (names.columns - 1) * names.columnSpacing) / names.columns
                                    spacing: 7
                                    Rectangle {
                                        width: 14
                                        height: 14
                                        radius: 4
                                        y: 3
                                        color: side.modelData.yes ? Theme.layer : Theme.layerNo
                                    }
                                    Words {
                                        width: side.width - 21
                                        text: side.modelData.name
                                        font { pixelSize: 15; weight: Font.Bold }
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                        lineHeight: 1
                                    }
                                }
                            }
                        }
                    }
                }
            }
            GroupDays {
                visible: group.isPicked
                width: parent.width
            }
        }
    }
}
