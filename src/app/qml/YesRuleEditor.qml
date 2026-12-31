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
                            color: App.yesNo.rows.length > 0 && App.yesNo.rows[0].key === App.yesNo.editing ? Theme.up : Theme.layer
                        }
                        Rectangle {
                            anchors.bottom: yes.top
                            width: parent.width - 2
                            height: parent.height * bar.modelData.no
                            color: Theme.line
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
        Field {
            id: name
            width: parent.width
            label: qsTr("What to call it (optional)")
            placeholder: box.rule.suggestedName ?? ""
            input.maximumLength: 30
            input.onEditingFinished: App.yesNo.setYesName(text)
            Component.onCompleted: text = box.rule.yesName ?? ""
            Connections {
                target: App.yesNo
                function onChanged() {
                    if (!name.input.activeFocus)
                        name.text = box.rule.yesName ?? ""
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
                    App.yesNo.setYesName(name.text)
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
