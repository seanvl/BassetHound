// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// The rows of yes and no, with their names next to them. A name opens its rule.
Column {
    id: view

    signal edit(string key)

    readonly property bool narrow: width < 460
    readonly property real plotLeft: names.width
    readonly property bool hasAny: App.yesNo.mixes.length > 0 || !App.yesNo.grouped

    spacing: 10

    Row {
        spacing: 6
        Repeater {
            model: [[true, qsTr("Group alike days")], [false, qsTr("By date")]]
            PushButton {
                required property var modelData
                text: modelData[1]
                chosen: App.yesNo.grouped === modelData[0]
                leftPadding: view.narrow ? 12 : 18
                font.pixelSize: view.narrow ? 15 : 16
                onClicked: App.yesNo.grouped = modelData[0]
            }
        }
    }
    Item {
        width: parent.width
        height: chart.height
        Column {
            id: names
            y: chart.firstRow
            width: view.narrow ? 124 : 180
            spacing: chart.rowGap
            Repeater {
                model: App.yesNo.rows
                AbstractButton {
                    id: row
                    required property int index
                    required property var modelData
                    width: names.width - 8
                    height: chart.rowHeight
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("%1 or %2, %3. Change what counts as yes.").arg(modelData.yes).arg(modelData.no).arg(modelData.rule)
                    onClicked: view.edit(modelData.key)
                    Keys.onReturnPressed: clicked()
                    Keys.onEnterPressed: clicked()
                    background: Rectangle {
                        radius: 8
                        color: row.hovered || App.yesNo.editing === row.modelData.key ? Theme.soft : "transparent"
                        border { width: row.visualFocus ? 3 : 0; color: Theme.focus }
                    }
                    contentItem: Item {
                        Column {
                            width: parent.width
                            anchors.verticalCenter: parent.verticalCenter
                            Repeater {
                                model: [[row.modelData.yes, row.index === 0 ? Theme.up : Theme.layer],
                                    [row.modelData.no, row.index === 0 ? Theme.down : Theme.layerNo]]
                                Row {
                                    id: side
                                    required property var modelData
                                    spacing: 6
                                    Rectangle {
                                        width: 12
                                        height: 12
                                        radius: 3
                                        color: side.modelData[1]
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Words {
                                        width: names.width - 26
                                        text: side.modelData[0]
                                        font { pixelSize: 14; weight: Font.Bold }
                                        wrapMode: Text.NoWrap
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                            Words {
                                quiet: true
                                text: row.modelData.rule
                                font { pixelSize: 13; underline: true }
                                wrapMode: Text.NoWrap
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
        YesNoChart {
            id: chart
            x: names.width
            width: parent.width - x
            height: chart.firstRow + App.yesNo.rows.length * (chart.rowHeight + chart.rowGap) + (App.yesNo.grouped ? 12 : 32)
            source: App.yesNo
            activeFocusOnTab: true
            ink: Theme.ink
            muted: Theme.muted
            mainColor: Theme.up
            mainNoColor: Theme.down
            layerColor: Theme.layer
            layerNoColor: Theme.layerNo
            pickColor: Theme.focus
            pickedBack: Theme.soft
            Accessible.role: Accessible.Chart
            Accessible.name: qsTr("Yes and no for each day. %1: %2").arg(App.yesNo.pickedTitle).arg(App.yesNo.pickedText)
        }
    }
    Words {
        visible: App.yesNo.against.length > 0
        quiet: true
        font.pixelSize: 14
        text: qsTr("\u25b2 Unlike its group")
    }
    Words {
        quiet: true
        font.pixelSize: 14
        text: App.yesNo.note
    }
    Rectangle {
        visible: view.hasAny
        width: parent.width
        height: Math.max(66, picked.height + 22)
        radius: 14
        color: Theme.soft
        Column {
            id: picked
            x: 14
            y: 11
            width: parent.width - 28
            Words { text: App.yesNo.pickedTitle; font { pixelSize: 15; weight: Font.Bold } }
            Words { text: App.yesNo.pickedText; font.pixelSize: 15 }
        }
    }
}
