// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Each row of the chart as yes or no, with its name and rule beside it. Alike days are
// together, or every day is there in order of date.
Column {
    id: view

    signal edit(string key)

    property bool isTall: false // where there is height to spare
    readonly property bool narrow: width < 620
    readonly property real plotLeft: names.width
    // What the colors mean, where it isn't written on them.
    readonly property bool namesSides: !App.yesNo.grouped || chart.isCrowded

    // As wide as the names and rules need, so that neither is cut, and never too much of the chart.
    // Whether both sides of a row are named here is worked out from the narrower of the two widths,
    // and not from the chart, whose width depends on this one.
    readonly property real most: Math.max(256, width * 0.45)
    readonly property real namesWidth: widthFor(false)
    readonly property bool isFull: !App.yesNo.grouped || chart.isCrowdedAt(width - namesWidth)
    readonly property real leftWidth: narrow ? 132 : isFull ? Math.max(namesWidth, widthFor(true)) : namesWidth

    function nameWidth(row, both) {
        if (both)
            return 20 + Math.max(sideMetrics.advanceWidth(row.yes), sideMetrics.advanceWidth(row.no))
        // A name of several words can take two lines, but no word is broken.
        const word = Math.max(...row.name.split(" ").map(word => nameMetrics.advanceWidth(word)))
        return 2 + Math.max(word, Math.min(120, nameMetrics.advanceWidth(row.name)))
    }
    function ruleWidth(row) {
        return 24 + ruleMetrics.advanceWidth(row.shortRule + " \u25be")
    }
    function widthFor(both) {
        const wanted = App.yesNo.rows.reduce((most, row) => Math.max(most, nameWidth(row, both) + ruleWidth(row)), 0) + 20
        return Math.ceil(Math.max(220, Math.min(most, wanted)))
    }

    spacing: 10

    FontMetrics { id: nameMetrics; font { pixelSize: 16; weight: Font.Bold } }
    FontMetrics { id: sideMetrics; font { pixelSize: 14; weight: Font.Bold } }
    FontMetrics { id: ruleMetrics; font { pixelSize: 15; weight: Font.DemiBold } }

    Item {
        width: parent.width
        height: chart.neededHeight
        Column {
            id: names
            y: chart.firstRow
            width: view.leftWidth
            spacing: chart.rowGap
            Repeater {
                model: App.yesNo.rows
                AbstractButton {
                    id: row
                    required property int index
                    required property var modelData
                    readonly property var sides: [[modelData.yes, index === 0 ? Theme.up : Theme.layer],
                        [modelData.no, index === 0 ? Theme.down : Theme.layerNo]]
                    width: names.width - (view.narrow ? 8 : 12)
                    height: index === 0 ? chart.mainHeight : chart.rowHeight
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("%1 or %2, %3. Change what counts as yes.").arg(modelData.yes).arg(modelData.no).arg(modelData.rule)
                    onClicked: view.edit(modelData.key)
                    Keys.onReturnPressed: clicked()
                    Keys.onEnterPressed: clicked()
                    background: Item {}
                    contentItem: Item {
                        Words {
                            visible: !view.namesSides
                            width: parent.width - rule.width - 8
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.modelData.name
                            font { pixelSize: 16; weight: Font.Bold }
                            wrapMode: Text.WordWrap
                            lineHeight: 1
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        Column {
                            visible: view.namesSides
                            width: parent.width - (view.narrow ? 0 : rule.width + 8)
                            anchors.verticalCenter: parent.verticalCenter
                            Repeater {
                                model: row.sides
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
                                        width: side.parent.width - 18
                                        text: side.modelData[0]
                                        font { pixelSize: 14; weight: Font.Bold }
                                        wrapMode: Text.NoWrap
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }
                        // The whole row can be tapped. This shows that there is something to change.
                        Rectangle {
                            id: rule
                            visible: !view.narrow
                            readonly property bool isOpen: App.yesNo.editing === row.modelData.key
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            width: Math.min(view.ruleWidth(row.modelData), row.width - 8 - Math.min(view.nameWidth(row.modelData, view.isFull), row.width * 0.5))
                            height: 42
                            radius: 13
                            color: isOpen ? Theme.ink : row.hovered ? Theme.soft : "transparent"
                            border { width: row.visualFocus ? 3 : 1.5; color: row.visualFocus ? Theme.focus : isOpen ? Theme.ink : Theme.line }
                            Words {
                                id: ruleText
                                x: 11
                                width: parent.width - 22
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.shortRule + " \u25be"
                                color: rule.isOpen ? Theme.back : Theme.ink
                                font { pixelSize: 15; weight: Font.DemiBold }
                                wrapMode: Text.NoWrap
                                elide: Text.ElideMiddle
                                lineHeight: 1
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
            height: neededHeight
            source: App.yesNo
            mainHeight: view.narrow ? 48 : view.isTall ? 72 : 64
            rowHeight: view.narrow ? 44 : view.isTall ? 60 : 52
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
    YesNoLegend {
        visible: App.yesNo.grouped
        width: parent.width
        showsColors: !view.namesSides
    }
    Words {
        visible: !App.yesNo.grouped && App.yesNo.against.length > 0
        quiet: true
        font.pixelSize: 14
        text: qsTr("\u25b2 Unlike its group")
    }
    Words {
        visible: text !== ""
        quiet: true
        font.pixelSize: 14
        text: App.yesNo.missing
    }
    Rectangle {
        visible: App.yesNo.grouped ? App.yesNo.pickedMix >= 0 : App.yesNo.rows.length > 0
        width: parent.width
        height: picked.height + 22
        radius: 14
        color: Theme.soft
        Column {
            id: picked
            x: 14
            y: 11
            width: parent.width - 28
            Words { text: App.yesNo.pickedTitle; font { pixelSize: 16; weight: Font.Bold } }
            Words { text: App.yesNo.pickedText; font.pixelSize: 15 }
            GroupDays { width: parent.width }
        }
    }
}
