// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The chart over the full width, and the answer below it.
Page {
    id: page

    readonly property bool empty: App.measureName === ""
    readonly property bool isNarrow: width < 700 // a phone, or half of an iPad
    readonly property int answerColumns: width - aside >= 1000 ? 3 : isNarrow ? 1 : 2
    readonly property bool showsCards: App.asYesNo && App.yesNo.grouped && isNarrow
    property bool unfolded: false // for pictures of the app

    widest: 1340
    covered: bars.height
    aside: list.opened && list.isBeside ? list.width : 0

    function openList() {
        contentY = 0
        list.open()
    }

    function openGroups() {
        App.groups.start()
        groupsDialog.open()
    }

    function openHelp() {
        help.open()
    }

    function openAnswers() {
        answersSheet.open()
    }

    // On a phone, what was asked for is further down.
    function scrollTo(item, above) {
        Qt.callLater(() => contentY = Math.max(0, Math.min(contentHeight - height,
            item.mapToItem(contentItem, 0, 0).y - above)))
    }

    ChartHeader {
        id: header
        width: parent.width
        isNarrow: page.isNarrow
        onHelpWanted: help.open()
        onAnswersWanted: answersSheet.open()
        onGroupsWanted: page.openGroups()
        onListWanted: list.opened ? list.close() : page.openList()
    }
    Words {
        visible: page.empty
        text: qsTr("The chart opens by itself on something measured, such as mood or any set of numbers. Import data "
                 + "that has one. Or go to Manage data, tap a medication or anything else, and choose \u201cOpen the chart on this\u201d.")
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

    Column {
        visible: !page.empty && App.asYesNo
        width: parent.width
        spacing: 12
        // On a phone the answer comes first, and then the groups below each other.
        Verdict {
            visible: page.isNarrow && answer.sentence !== undefined && App.memory.counting === ""
            width: parent.width
            isSmall: true
            answer: App.yesNo.answer
        }
        YesNoRows {
            id: yesNoRows
            visible: !page.showsCards
            width: parent.width
            isTall: page.fullHeight > 1000
            onEdit: key => {
                App.yesNo.editing = App.yesNo.editing === key ? "" : key
                if (App.yesNo.editing !== "" && page.isNarrow)
                    page.scrollTo(yesNo, page.height * 0.3)
            }
        }
        YesNoGroups {
            visible: page.showsCards
            width: parent.width
        }
        YesNoLegend {
            visible: page.showsCards
            width: parent.width
        }
        Words {
            visible: page.showsCards && text !== ""
            quiet: true
            font.pixelSize: 14
            text: App.yesNo.missing
        }
    }

    Column {
        visible: !page.empty && !App.asYesNo
        width: parent.width
        spacing: 6
        Item {
            width: parent.width
            height: Math.max(words.height, scale.visible ? scale.height : 0, compact.visible ? compact.height : 0)
            // Next to each other where there is room, so that the chart gets the height.
            Flow {
                id: words
                width: parent.width - (scale.visible ? scale.width + 12 : compact.visible ? compact.width + 10 : 0)
                anchors.verticalCenter: parent.verticalCenter
                spacing: page.isNarrow ? 0 : 10
                // Measured apart from the texts: a text that wraps to a width taken from
                // its own implicitWidth can go round in circles.
                FontMetrics {
                    id: headingSize
                    font: heading.font
                }
                FontMetrics {
                    id: detailSize
                    font: detail.font
                }
                Words {
                    id: heading
                    width: Math.min(Math.ceil(headingSize.advanceWidth(text)) + 2, parent.width)
                    text: chart.heading
                    font { pixelSize: page.isNarrow ? 18 : 19; weight: Font.ExtraBold }
                }
                Words {
                    id: detail
                    width: page.isNarrow ? parent.width
                                         : Math.min(Math.ceil(detailSize.advanceWidth(text)) + 2, parent.width)
                    height: page.isNarrow ? implicitHeight : heading.height
                    verticalAlignment: Text.AlignVCenter
                    quiet: true
                    text: chart.detail
                    font.pixelSize: page.isNarrow ? 14 : 15
                }
            }
            Segments {
                id: scale
                visible: !page.isNarrow && chart.canSqueeze
                anchors.right: parent.right
                options: [{key: false, text: qsTr("Full scale")}, {key: true, text: qsTr("Compact")}]
                current: App.chartSettings.compact
                onChosen: compact => App.chartSettings.compact = compact
            }
            PushButton {
                id: compact
                visible: page.isNarrow && chart.canSqueeze
                anchors.right: parent.right
                height: 44
                leftPadding: 12
                font.pixelSize: 15
                text: qsTr("Compact")
                chosen: App.chartSettings.compact
                Accessible.checkable: true
                Accessible.checked: chosen
                Accessible.description: qsTr("Squeezes levels that no day reached.")
                onClicked: App.chartSettings.compact = !chosen
            }
        }
        MeasureChart {
            id: chart
            width: parent.width
            height: neededHeight
            levelHeight: page.isNarrow ? 36 : page.fullHeight > 1000 ? 56 : 40
            compact: App.chartSettings.compact
            source: App
            days: App.memory.days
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
            visible: text !== ""
            quiet: true
            text: chart.marks
            font.pixelSize: 14
        }
    }
    MemoryRows {
        width: parent.width
        plotLeft: App.asYesNo ? yesNoRows.plotLeft : chart.plotLeft
        selectedAt: App.asYesNo ? -1 : chart.selectedAt
        Component.onCompleted: visible = Qt.binding(() => shown.length > 0 && !page.empty)
    }

    Rectangle {
        visible: !page.empty && !(page.isNarrow && App.asYesNo)
        width: parent.width
        height: 1
        color: Theme.line
    }
    AnswerPanel {
        id: answers
        visible: !page.empty && !App.asYesNo && App.memory.counting === ""
        width: parent.width
        columns: page.answerColumns
        days: App.memory.days
        unfolded: page.unfolded
        onAddLayer: page.openList()
        onChangeCity: layers.askCity()
    }
    YesNoPanel {
        id: yesNo
        visible: !page.empty && App.asYesNo && App.memory.counting === ""
        width: parent.width
        columns: page.answerColumns
        showsAnswer: !page.isNarrow
        showsGroups: !page.isNarrow && App.yesNo.grouped && yesNoRows.namesSides
        onAddLayer: page.openList()
    }
    MemoryAnswer {
        id: remembered
        visible: App.memory.counting !== ""
        width: Math.min(620, parent.width)
        Component.onCompleted: if (visible) page.scrollTo(remembered, page.isNarrow ? 20 : page.height * 0.45)
    }

    // What stays at the bottom while the page scrolls.
    Column {
        id: bars
        parent: page
        anchors { left: parent.left; right: parent.right; rightMargin: page.aside; bottom: parent.bottom }
        Item {
            visible: notice.visible
            width: parent.width
            height: notice.height + 12 + (bar.visible ? 0 : Math.max(12, page.bottomEdge))
            ImportNotice {
                id: notice
                visible: App.wizard.isNews && !page.empty
                x: page.isNarrow ? 10 : page.margin
                width: parent.width - 2 * x
                onAnswersWanted: answersSheet.open()
            }
        }
        Rectangle {
            id: bar
            visible: page.isNarrow && !page.empty
            width: parent.width
            height: 64 + page.bottomEdge
            color: Theme.back
            Rectangle { x: page.margin; width: parent.width - 2 * x; height: 1; color: Theme.line }
            PushButton {
                id: yours
                x: page.margin
                y: 8
                width: parent.width - 2 * page.margin - log.width - 10
                height: 48
                leftPadding: 10
                text: App.layerListName
                badge: App.layers.length > 0 ? App.layers.length : ""
                Accessible.name: qsTr("%1: choose what is on the chart").arg(App.layerListName)
                onClicked: list.opened ? list.close() : list.open()
            }
            PushButton {
                id: log
                anchors { right: parent.right; rightMargin: page.margin }
                y: 8
                width: page.width < 360 ? 92 : 118
                leftPadding: 10
                height: 48
                look: "main"
                text: qsTr("+ Log")
                Accessible.name: qsTr("Log a new entry")
                onClicked: App.showLog()
            }
        }
    }

    ChartPanel {
        id: list
        parent: page
        isBeside: page.width >= 1090
        isBelow: page.isNarrow || !isBeside && page.fullHeight > page.width
        bottomEdge: page.bottomEdge
        x: page.width - width
        y: !isBelow ? 0 : page.isNarrow || Keyboard.covers > 0 ? Math.min(130, page.height * 0.2) : page.height * 0.45
        width: isBelow ? page.width : 390
        height: page.height - y - Keyboard.covers
        onWanted: row => {
            if (row.on)
                App.removeLayer(row.key)
            else
                layers.ask(row)
        }
    }

    Binding {
        target: App.yesNo
        property: "days"
        value: App.memory.days
    }

    GroupsDialog { id: groupsDialog }

    ChartHelp {
        id: help
        about: chart.key
        isNarrow: page.isNarrow
    }

    Sheet {
        id: answersSheet
        WizardAnswers {
            onClosed: answersSheet.close()
            onYourDataWanted: {
                answersSheet.close()
                page.openList()
            }
        }
    }

    LayerDialog {
        id: layers
        onReady: key => {
            App.addLayer(key)
            answers.picked = key
        }
    }
}
