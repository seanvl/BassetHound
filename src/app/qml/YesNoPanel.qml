// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// What the rows of yes and no say, or the rule of the row that is being changed.
Column {
    id: panel

    signal addLayer()

    readonly property int few: 3
    readonly property int fewMixes: 8
    property bool all: false
    readonly property var answer: App.yesNo.answer

    spacing: 10

    YesRuleEditor {
        visible: App.yesNo.editing !== ""
        width: parent.width
    }

    Column {
        visible: App.yesNo.editing === "" && App.yesNo.rows.length === 1
        width: parent.width
        spacing: 10
        Words {
            text: qsTr("What goes with %1?").arg(App.measureName)
            font { pixelSize: 26; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("Switch on anything in your project, and it becomes a row of its own.")
        }
        PushButton {
            look: "main"
            text: qsTr("Choose what to add")
            onClicked: panel.addLayer()
        }
    }

    Column {
        visible: App.yesNo.editing === "" && panel.answer.sentence !== undefined
        width: parent.width
        spacing: 10
        Rectangle {
            width: verdict.width + 20
            height: verdict.height + 10
            radius: 8
            color: Theme.soft
            Words {
                id: verdict
                x: 10
                y: 5
                width: implicitWidth
                text: panel.answer.verdict ?? ""
                font { pixelSize: 14; weight: Font.Bold }
            }
        }
        Words {
            text: panel.answer.sentence ?? ""
            font { pixelSize: 26; weight: Font.ExtraBold }
            lineHeight: 1.05
        }
        Words { text: panel.answer.more ?? "" }
        Words {
            visible: text !== ""
            quiet: true
            text: panel.answer.rest ?? ""
        }
    }

    Column {
        visible: App.yesNo.editing === "" && App.yesNo.rows.length > 1 && App.yesNo.mixes.length > 0
        width: parent.width
        Words {
            text: App.yesNo.mixesTitle
            font { pixelSize: 17; weight: Font.Bold }
            topPadding: 10
            bottomPadding: 6
        }
        Repeater {
            model: panel.all ? App.yesNo.mixes : App.yesNo.mixes.slice(0, panel.fewMixes)
            AbstractButton {
                id: mix
                required property int index
                required property var modelData
                width: panel.width
                height: name.height + 50
                Accessible.role: Accessible.Button
                Accessible.name: modelData.name + ": " + modelData.percent + ", " + modelData.days
                onClicked: {
                    App.yesNo.grouped = true
                    App.yesNo.pickMix(index)
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                background: Rectangle {
                    color: mix.hovered || App.yesNo.pickedMix === mix.index ? Theme.soft : "transparent"
                    border { width: mix.visualFocus ? 3 : 0; color: Theme.focus }
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                }
                contentItem: Item {
                    Words {
                        id: name
                        y: 8
                        width: parent.width - count.width - 12
                        text: mix.modelData.name
                        font { pixelSize: 15; weight: Font.DemiBold }
                    }
                    Words {
                        id: count
                        y: 8
                        width: implicitWidth
                        anchors.right: parent.right
                        text: mix.modelData.percent
                        font { pixelSize: 15; weight: Font.DemiBold }
                    }
                    Words {
                        id: days
                        y: name.y + name.height
                        quiet: true
                        text: mix.modelData.days
                        font.pixelSize: 13
                    }
                    Rectangle {
                        y: days.y + days.height + 4
                        width: parent.width
                        height: 8
                        radius: 4
                        color: Theme.down
                        Rectangle {
                            visible: width > 0
                            width: parent.width * mix.modelData.share
                            height: 8
                            radius: 4
                            color: Theme.up
                        }
                    }
                }
            }
        }
        Words {
            text: qsTr("Days unlike their group: %1").arg(App.yesNo.against.length)
            font { pixelSize: 17; weight: Font.Bold }
            topPadding: 16
            bottomPadding: 6
        }
        Repeater {
            model: panel.all ? App.yesNo.against : App.yesNo.against.slice(0, panel.few)
            AbstractButton {
                id: day
                required property var modelData
                width: panel.width
                height: about.height + 16
                Accessible.role: Accessible.Button
                Accessible.name: modelData.date + ". " + modelData.values
                onClicked: App.yesNo.pickDay(modelData.day)
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                background: Rectangle {
                    color: day.hovered ? Theme.soft : "transparent"
                    border { width: day.visualFocus ? 3 : 0; color: Theme.focus }
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                }
                contentItem: Item {
                    Column {
                        id: about
                        y: 8
                        width: parent.width
                        Words { text: day.modelData.date; font { pixelSize: 15; weight: Font.DemiBold } }
                        Words { quiet: true; text: day.modelData.values; font.pixelSize: 14 }
                    }
                }
            }
        }
        PushButton {
            visible: App.yesNo.against.length > panel.few || App.yesNo.mixes.length > panel.fewMixes
            look: "link"
            text: panel.all ? qsTr("Show fewer") : qsTr("Show all")
            onClicked: panel.all = !panel.all
        }
    }
}
