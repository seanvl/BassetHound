// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// The groups of alike days below each other, for a narrow screen or for many of them.
Column {
    id: groups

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
                Accessible.name: group.modelData.name + ": " + group.modelData.percent + ", " + group.modelData.days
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
                            height: Math.max(names.height, figures.height)
                            Column {
                                id: names
                                width: parent.width - figures.width - 8
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 6
                                Words {
                                    visible: group.modelData.sides.length === 0
                                    text: group.modelData.name
                                    font.weight: Font.Bold
                                }
                                Repeater {
                                    model: group.modelData.sides
                                    Row {
                                        id: side
                                        required property var modelData
                                        spacing: 7
                                        Rectangle {
                                            width: 14
                                            height: 14
                                            radius: 4
                                            y: 3
                                            color: side.modelData.yes ? Theme.layer : Theme.layerNo
                                        }
                                        Words {
                                            width: names.width - 21
                                            text: side.modelData.name
                                            font.weight: Font.Bold
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                            lineHeight: 1
                                        }
                                    }
                                }
                            }
                            Column {
                                id: figures
                                width: Math.min(groups.width * 0.5, Math.max(share.implicitWidth, count.implicitWidth))
                                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                Words {
                                    id: share
                                    text: group.modelData.percent
                                    horizontalAlignment: Text.AlignRight
                                    font { pixelSize: 18; weight: Font.ExtraBold }
                                }
                                Words {
                                    id: count
                                    quiet: true
                                    text: group.modelData.days
                                    horizontalAlignment: Text.AlignRight
                                    font.pixelSize: 14
                                }
                            }
                        }
                        ShareBar {
                            width: parent.width
                            height: 24
                            share: group.modelData.share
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
