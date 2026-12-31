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
                visible: !logs.visible
                text: qsTr("+ Log")
                Accessible.name: qsTr("Log something")
                onClicked: App.showLog()
            }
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
        text: qsTr("The chart needs something measured, such as mood or any set of numbers. Import a file "
                 + "that has one, or change how your data is read.")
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
                // On a phone the name of the measure needs the space at the top.
                PushButton {
                    id: logs
                    visible: page.width < 520 && !page.empty
                    text: qsTr("+ Log")
                    Accessible.name: qsTr("Log something")
                    onClicked: App.showLog()
                }
            }
            Row {
                id: ranges
                property int days: 182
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
                        onClicked: ranges.days = modelData[0]
                    }
                }
            }
            YesNoRows {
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
        }
        AnswerPanel {
            id: answers
            visible: !App.asYesNo
            width: split.columns === 2 ? split.width - split.chartWidth - 44 : split.width
            days: ranges.days
            onAddLayer: page.openList()
            onChangeCity: layers.askCity()
        }
        YesNoPanel {
            id: yesNo
            visible: App.asYesNo
            width: answers.width
            onAddLayer: page.openList()
        }
    }
    Flow {
        width: parent.width
        spacing: 10
        topPadding: 6
        PushButton {
            text: qsTr("Import a file")
            onClicked: App.showImport()
        }
        PushButton {
            text: qsTr("Edit data")
            onClicked: App.editData()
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
