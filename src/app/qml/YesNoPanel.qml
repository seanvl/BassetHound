// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What the rows say together and one at a time, and the rule of the row that is being changed.
Column {
    id: panel

    property int columns: 1
    property bool showsAnswer: true // false where the answer is above the chart
    property bool showsGroups: false // where the chart has no room for the names
    signal addLayer()

    readonly property int few: 3
    readonly property bool isAlone: App.yesNo.rows.length === 1
    readonly property real each: (width - (columns - 1) * parts.columnSpacing) / columns
    property bool all: false
    property alias rulesOpen: rules.isOpen

    spacing: 16

    Grid {
        id: parts
        width: parent.width
        columns: Math.min(2, panel.columns)
        columnSpacing: 40
        rowSpacing: 16

        Column {
            width: panel.each
            spacing: 14
            Fold {
                id: rules
                visible: panel.columns === 1
                title: qsTr("What counts as good, taken and more")
                isOpen: App.yesNo.editing !== ""
                Repeater {
                    model: App.yesNo.rows
                    PushButton {
                        required property var modelData
                        width: parent.width
                        text: modelData.name
                        hint: modelData.rule
                        chosen: App.yesNo.editing === modelData.key
                        Accessible.name: qsTr("%1, %2. Change what counts as yes.").arg(modelData.name).arg(modelData.rule)
                        onClicked: App.yesNo.editing = chosen ? "" : modelData.key
                    }
                }
            }
            YesRuleEditor {
                visible: App.yesNo.editing !== ""
                width: parent.width
            }
            Column {
                visible: App.yesNo.editing === "" && panel.isAlone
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
            Verdict {
                visible: panel.showsAnswer && App.yesNo.editing === "" && answer.sentence !== undefined
                width: parent.width
                answer: App.yesNo.answer
            }
        }
        Column {
            visible: !panel.isAlone && App.yesNo.comparisons.length > 0
            width: panel.columns === 3 ? 2 * panel.each + parts.columnSpacing : panel.each
            spacing: 12
            Words {
                text: App.yesNo.comparisonsTitle
                font { pixelSize: 17; weight: Font.ExtraBold }
            }
            Grid {
                id: ones
                width: parent.width
                columns: panel.columns === 3 ? 2 : 1
                columnSpacing: parts.columnSpacing
                rowSpacing: 18
                Repeater {
                    model: App.yesNo.comparisons
                    Comparison { width: panel.each }
                }
            }
        }
    }
    Column {
        visible: !panel.isAlone
        width: parent.width
        Fold {
            visible: panel.showsGroups
            title: App.yesNo.mixesTitle
            YesNoGroups { width: parent.width }
        }
        Fold {
            visible: App.yesNo.against.length > 0
            title: qsTr("Days unlike their group: %1").arg(App.yesNo.against.length)
            Repeater {
                model: panel.all ? App.yesNo.against.slice(0, 100) : App.yesNo.against.slice(0, panel.few)
                Column {
                    id: day
                    required property var modelData
                    width: panel.width
                    Words { text: day.modelData.date; font { pixelSize: 15; weight: Font.DemiBold } }
                    Words { quiet: true; text: day.modelData.values; font.pixelSize: 14 }
                }
            }
            Words {
                visible: panel.all && App.yesNo.against.length > 100
                quiet: true
                text: qsTr("These are the newest 100.")
                font.pixelSize: 14
            }
            PushButton {
                visible: App.yesNo.against.length > panel.few
                look: "link"
                text: panel.all ? qsTr("Show fewer") : qsTr("Show more")
                onClicked: panel.all = !panel.all
            }
        }
    }
}
