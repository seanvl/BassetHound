// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Page {
    id: page

    readonly property bool empty: App.measureName === ""

    widest: 1180

    function openList() {
        contentY = 0
        list.open()
    }

    function openGroups() {
        App.groups.start()
        groupsDialog.open()
    }

    PushButton {
        look: "link"
        text: "\u2039 " + App.projectName
        Accessible.name: qsTr("Back to projects. This project is %1.").arg(App.projectName)
        width: Math.min(implicitWidth, parent.width)
        onClicked: App.showProjects()
    }
    Item {
        width: parent.width
        height: Math.max(title.height, buttons.height)
        Title {
            id: title
            width: parent.width - buttons.width - 12
            anchors.verticalCenter: parent.verticalCenter
            text: page.empty ? qsTr("Nothing to chart yet") : App.measureName
        }
        Row {
            id: buttons
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
            PushButton {
                id: yours
                visible: !page.empty
                text: App.layerListName
                badge: App.layerList.offCount > 0 ? qsTr("%1 more").arg(App.layerList.offCount) : ""
                chosen: list.opened
                Accessible.name: qsTr("%1: choose what is on the chart").arg(App.layerListName)
                onClicked: list.opened ? list.close() : page.openList()

                LayerPopup {
                    id: list
                    highest: Math.max(240, Math.min(page.width < 700 ? 360 : 480, page.height - 130))
                    width: Math.min(370, page.width - 2 * page.margin)
                    onWanted: row => {
                        if (row.on)
                            App.removeLayer(row.key)
                        else
                            layers.ask(row)
                    }
                }
            }
        }
    }
    Words {
        visible: page.empty
        text: qsTr("The chart needs something measured, such as mood or any set of numbers. Import data "
                 + "that has one, or change how your data is read.")
    }

    DataButtons { visible: page.empty }

    Row {
        visible: App.memory.message !== ""
        width: parent.width
        spacing: 12
        Words {
            width: Math.min(implicitWidth, parent.width - (undo.visible ? undo.width + 12 : 0))
            anchors.verticalCenter: parent.verticalCenter
            text: App.memory.message
            font.weight: Font.Bold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        PushButton {
            id: undo
            visible: App.memory.canUndo
            look: "link"
            text: qsTr("Undo")
            onClicked: App.memory.undo()
        }
    }

    WizardAnswers {
        visible: !page.empty && split.columns === 1 && App.wizard.summary !== ""
        canFold: true
        onYourDataWanted: page.openList()
    }

    Grid {
        id: split
        visible: !page.empty
        width: parent.width
        columns: page.width >= 1000 ? 2 : 1
        columnSpacing: 44
        rowSpacing: 24
        readonly property real chartWidth: columns === 2 ? (width - 44) * 0.62 : width

        Column {
            width: split.chartWidth
            spacing: 14

            Flow {
                width: parent.width
                spacing: 6
                PushButton {
                    text: qsTr("Over time")
                    leftPadding: page.width < 520 ? 14 : 18
                    chosen: !App.asYesNo && !App.asGroups
                    onClicked: App.asGroups ? App.asGroups = false : App.asYesNo = false
                }
                PushButton {
                    text: qsTr("Yes or no")
                    leftPadding: page.width < 520 ? 14 : 18
                    chosen: App.asYesNo
                    onClicked: App.asYesNo = true
                }
                // The first time, there is something to set up.
                PushButton {
                    visible: App.groups.fits
                    text: qsTr("My groups")
                    leftPadding: page.width < 520 ? 14 : 18
                    chosen: App.asGroups
                    onClicked: App.groups.made ? App.asGroups = true : page.openGroups()
                }
                PushButton {
                    visible: App.asGroups
                    text: qsTr("Edit groups")
                    onClicked: page.openGroups()
                }
            }
            Row {
                id: ranges
                readonly property int days: App.memory.days // kept while its screens show
                spacing: 6
                Repeater {
                    model: [[7, qsTr("Week")], [30, qsTr("Month")], [182, page.width < 520 ? qsTr("6 mo.") : qsTr("6 months")],
                        [365, qsTr("Year")], [0, qsTr("All")]]
                    PushButton {
                        required property var modelData
                        text: modelData[1]
                        chosen: ranges.days === modelData[0]
                        leftPadding: page.width < 520 ? 9 : 16
                        font.pixelSize: page.width < 520 ? 15 : 16
                        onClicked: App.memory.days = modelData[0]
                    }
                }
            }
            YesNoRows {
                id: yesNoRows
                visible: App.asYesNo
                width: parent.width
                onEdit: key => {
                    App.yesNo.editing = App.yesNo.editing === key ? "" : key
                    // On a phone the answers to that are further down.
                    if (App.yesNo.editing !== "" && split.columns === 1)
                        Qt.callLater(() => page.contentY = Math.max(0, Math.min(page.contentHeight - page.height,
                            yesNo.mapToItem(page.contentItem, 0, 0).y - page.height * 0.45)))
                }
            }
            Column {
                visible: !App.asYesNo
                width: parent.width
                Words {
                    text: chart.heading
                    font { pixelSize: 20; weight: Font.Bold }
                }
                Words {
                    quiet: true
                    text: chart.detail
                    font.pixelSize: 15
                }
            }
            MeasureChart {
                id: chart
                visible: !App.asYesNo
                width: parent.width
                height: Math.max(290, Math.min(440, page.height - 390)) + layersHeight
                source: App
                days: ranges.days
                focus: true
                activeFocusOnTab: true
                ink: Theme.ink
                muted: Theme.muted
                gridLine: Theme.line
                pleasant: Theme.up
                unpleasant: Theme.down
                layerColor: Theme.layer
                Accessible.role: Accessible.Chart
                Accessible.name: App.measureName + ". " + chart.spoken
            }
            Words {
                visible: !App.asYesNo
                quiet: true
                text: chart.key
                font.pixelSize: 14
            }
            MemoryRows {
                width: parent.width
                plotLeft: App.asYesNo ? yesNoRows.plotLeft : chart.plotLeft
                selectedAt: App.asYesNo ? -1 : chart.selectedAt
            }
            DataButtons {}
        }
        Column {
            width: split.columns === 2 ? split.width - split.chartWidth - 44 : split.width
            spacing: 24
            WizardAnswers {
                visible: split.columns === 2 && App.wizard.summary !== ""
                onYourDataWanted: page.openList()
            }
            AnswerPanel {
                id: answers
                visible: !App.asYesNo && App.memory.counting === ""
                width: parent.width
                days: ranges.days
                onAddLayer: page.openList()
                onChangeCity: layers.askCity()
            }
            YesNoPanel {
                id: yesNo
                visible: App.asYesNo && App.memory.counting === ""
                width: answers.width
                onAddLayer: page.openList()
            }
            MemoryAnswer {
                id: remembered
                visible: App.memory.counting !== ""
                width: answers.width
                // On a phone the answer is further down.
                Component.onCompleted: {
                    if (visible && split.columns === 1)
                        Qt.callLater(() => page.contentY = Math.max(0, Math.min(page.contentHeight - page.height,
                            remembered.mapToItem(page.contentItem, 0, 0).y - 20)))
                }
            }
        }
    }

    Binding {
        target: App.yesNo
        property: "days"
        value: ranges.days
    }

    GroupsDialog { id: groupsDialog }

    LayerDialog {
        id: layers
        onReady: key => {
            App.addLayer(key)
            answers.picked = key
        }
    }
}
