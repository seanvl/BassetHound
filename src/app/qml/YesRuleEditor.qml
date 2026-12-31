// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Changes what counts as yes for one row. The rows follow while the line moves, and
// every change is saved.
Rectangle {
    id: box

    readonly property var rule: App.yesNo.editor
    readonly property string way: rule.way ?? ""

    readonly property bool first: App.yesNo.rows.length > 0 && App.yesNo.rows[0].key === App.yesNo.editing

    height: column.height + 36
    radius: 20
    color: Theme.back
    border { width: 1.5; color: Theme.line }

    Column {
        id: column
        x: 18
        y: 18
        width: parent.width - 36
        spacing: 12

        Words {
            text: qsTr("%1: what counts as yes?").arg(box.rule.name ?? "")
            font { pixelSize: 22; weight: Font.ExtraBold }
        }
        Words {
            visible: box.way !== "none"
            text: box.rule.rule ?? ""
            font { pixelSize: 18; weight: Font.Bold }
        }
        Column {
            visible: box.way === "from" && box.rule.bars !== undefined
            width: parent.width
            Row {
                id: bars
                width: parent.width
                height: 70
                Repeater {
                    model: box.rule.bars ?? []
                    Item {
                        id: bar
                        required property var modelData
                        width: bars.width / Math.max(1, (box.rule.bars ?? []).length)
                        height: bars.height
                        Rectangle {
                            id: yes
                            anchors.bottom: parent.bottom
                            width: parent.width - 2
                            height: parent.height * bar.modelData.yes
                            color: box.first ? Theme.up : Theme.layer
                        }
                        Rectangle {
                            anchors.bottom: yes.top
                            width: parent.width - 2
                            height: parent.height * bar.modelData.no
                            color: box.first ? Theme.down : Theme.layerNo
                        }
                    }
                }
            }
            Item {
                width: parent.width
                height: 22
                Words { quiet: true; width: implicitWidth; font.pixelSize: 13; text: box.rule.lowText ?? "" }
                Words { quiet: true; width: implicitWidth; font.pixelSize: 13; text: box.rule.highText ?? ""; anchors.right: parent.right }
            }
            Slider {
                id: slider
                width: parent.width
                height: 44
                from: box.rule.low ?? 0
                to: box.rule.high ?? 1
                stepSize: box.rule.step ?? 1
                snapMode: Slider.SnapAlways
                Accessible.name: qsTr("Where yes starts for %1").arg(box.rule.name ?? "")
                onMoved: App.yesNo.tryFrom(value)
                onPressedChanged: if (!pressed) App.yesNo.saveFrom(value)
                Keys.onReleased: event => {
                    if (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                        App.yesNo.saveFrom(value)
                }
                // Moving it replaces the value, so it is put back from what is saved.
                Binding {
                    target: slider
                    property: "value"
                    value: box.rule.from ?? 0
                    when: !slider.pressed
                }
                background: Rectangle {
                    y: slider.height / 2 - 3
                    width: slider.width
                    height: 6
                    radius: 3
                    color: Theme.line
                }
                handle: Rectangle {
                    x: slider.visualPosition * (slider.width - width)
                    y: slider.height / 2 - 13
                    width: 26
                    height: 26
                    radius: 13
                    color: Theme.ink
                    border { width: slider.visualFocus ? 3 : 0; color: Theme.focus }
                }
            }
        }
        Row {
            visible: box.way === "from" && (box.rule.canTurn ?? false)
            spacing: 8
            Repeater {
                model: [[false, qsTr("This or more")], [true, qsTr("This or less")]]
                PushButton {
                    required property var modelData
                    text: modelData[1]
                    leftPadding: 12
                    chosen: (box.rule.below ?? false) === modelData[0]
                    onClicked: App.yesNo.setBelow(modelData[0])
                }
            }
        }
        Flow {
            visible: box.way === "words"
            width: parent.width
            spacing: 8
            Repeater {
                model: box.rule.words ?? []
                PushButton {
                    required property var modelData
                    width: Math.min(implicitWidth, parent.width)
                    text: modelData.word
                    chosen: modelData.chosen
                    Accessible.checkable: true
                    Accessible.checked: modelData.chosen
                    onClicked: App.yesNo.toggleWord(modelData.word)
                }
            }
        }
        Words { text: box.rule.count ?? "" }
        Row {
            width: parent.width
            spacing: 12
            Field {
                id: yesName
                width: (parent.width - 12) / 2
                label: qsTr("Name for yes")
                placeholder: box.rule.suggestedYes ?? ""
                input.maximumLength: 30
                input.onEditingFinished: App.yesNo.setYesName(text)
                Component.onCompleted: text = box.rule.yesName ?? ""
            }
            Field {
                id: noName
                width: (parent.width - 12) / 2
                label: qsTr("Name for no")
                placeholder: box.rule.suggestedNo ?? ""
                input.maximumLength: 30
                input.onEditingFinished: App.yesNo.setNoName(text)
                Component.onCompleted: text = box.rule.noName ?? ""
            }
            Connections {
                target: App.yesNo
                function onChanged() {
                    if (!yesName.input.activeFocus)
                        yesName.text = box.rule.yesName ?? ""
                    if (!noName.input.activeFocus)
                        noName.text = box.rule.noName ?? ""
                }
            }
        }
        Words {
            quiet: true
            font.pixelSize: 14
            text: (box.rule.why ?? "") + " " + qsTr("Your records stay as they are.")
        }
        Flow {
            width: parent.width
            spacing: 10
            PushButton {
                look: "main"
                text: qsTr("Done")
                onClicked: {
                    App.yesNo.setYesName(yesName.text)
                    App.yesNo.setNoName(noName.text)
                    App.yesNo.editing = ""
                }
            }
            PushButton {
                visible: box.rule.isChanged ?? false
                height: 54
                text: qsTr("Use suggested")
                onClicked: App.yesNo.useSuggested()
            }
        }
    }
}
