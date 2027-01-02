// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What the chart shows and how, in two rows. On a narrow screen, the buttons for the list and
// for logging are in a bar at the bottom instead.
Column {
    id: header

    property bool isNarrow: false
    property string listName // empty when it isn't here
    signal helpWanted()
    signal groupsWanted()
    signal answersWanted()
    signal listWanted()

    readonly property alias listButton: yours
    readonly property var ranges: [{key: 7, text: qsTr("Week")}, {key: 30, text: qsTr("Month")},
        {key: 182, text: isNarrow ? qsTr("6 mo.") : qsTr("6 months")}, {key: 365, text: qsTr("Year")}, {key: 0, text: qsTr("All")}]
    readonly property bool empty: App.measureName === ""

    spacing: 12

    function act(what) {
        if (what === "import")
            App.showImport()
        else if (what === "manage")
            App.editData()
        else if (what === "groups")
            header.groupsWanted()
        else if (what === "answers")
            header.answersWanted()
        else
            App.yesNo.grouped = what === "alike"
    }

    Item {
        width: parent.width
        height: 44
        PushButton {
            id: back
            look: "link"
            underlined: false
            height: 44
            width: header.isNarrow ? 36 : Math.min(implicitWidth, parent.width * 0.3)
            font.pixelSize: header.isNarrow ? 26 : 16
            text: header.isNarrow ? "\u2039" : "\u2039 " + App.projectName
            Accessible.name: qsTr("Back to projects. This project is %1.").arg(App.projectName)
            onClicked: App.showProjects()
        }
        Title {
            id: title
            anchors { left: back.right; leftMargin: header.isNarrow ? 0 : 14; verticalCenter: parent.verticalCenter }
            width: Math.min(implicitWidth, buttons.x - x - 10)
            text: header.empty ? qsTr("Nothing to chart yet") : App.measureName
            font.pixelSize: header.isNarrow ? 24 : 26
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Words {
            visible: header.isNarrow && width > 50
            anchors { left: title.right; leftMargin: 8; baseline: title.baseline }
            width: Math.min(implicitWidth, buttons.x - x - 8)
            quiet: true
            text: qsTr("in %1").arg(App.projectName)
            font.pixelSize: 15
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Row {
            id: buttons
            anchors.right: parent.right
            spacing: header.isNarrow ? 0 : 8
            PushButton {
                id: yours
                visible: !header.isNarrow && !header.empty
                height: 44
                text: App.layerListName
                badge: App.layers.length > 0 ? App.layers.length : ""
                Accessible.name: qsTr("%1: choose what is on the chart").arg(App.layerListName)
                onClicked: header.listWanted()
            }
            PushButton {
                visible: !header.isNarrow && !header.empty
                look: "main"
                height: 44
                font.pixelSize: 16
                text: qsTr("+ Log")
                Accessible.name: qsTr("Log a new entry")
                onClicked: App.showLog()
            }
            PushButton {
                visible: header.isNarrow && !header.empty
                look: "link"
                underlined: false
                ink: Theme.ink
                width: 44
                height: 44
                leftPadding: 17
                text: "?"
                Accessible.name: qsTr("How to read this chart")
                onClicked: header.helpWanted()
            }
            PushButton {
                visible: !header.empty
                look: "link"
                underlined: false
                ink: Theme.ink
                width: 44
                height: 44
                leftPadding: 4
                text: "\u2022\u2022\u2022"
                Accessible.name: qsTr("More")
                onClicked: more.opened ? more.close() : more.open()
                ActionMenu {
                    id: more
                    options: [header.isNarrow && App.asYesNo ? {key: "alike", text: qsTr("Group alike days")} : null,
                        header.isNarrow && App.asYesNo ? {key: "dates", text: qsTr("Show days by date")} : null,
                        App.groups.fits && App.groups.made ? {key: "groups", text: qsTr("Edit groups")} : null,
                        App.wizard.summary !== "" ? {key: "answers", text: qsTr("Your answers from the import")} : null,
                        {key: "import", text: qsTr("Import data")}, {key: "manage", text: qsTr("Manage data")}]
                        .filter(option => option !== null)
                    current: header.isNarrow && App.asYesNo ? (App.yesNo.grouped ? "alike" : "dates") : undefined
                    onChosen: key => header.act(key)
                }
            }
        }
    }
    Item {
        visible: !header.empty
        width: parent.width
        height: choices.height
        Flow {
            id: choices
            width: parent.width - (header.isNarrow ? 0 : 52)
            spacing: header.isNarrow ? 8 : 12
            Segments {
                // The smallest screens have the time range in a row of its own.
                atLeast: !header.isNarrow ? 0 : header.width < 340 ? header.width : header.width - range.width - 8
                side: header.isNarrow ? 6 : 14
                size: header.isNarrow ? 15 : 16
                options: [{key: "time", text: qsTr("Over time")}, {key: "yes", text: qsTr("Yes or no")}]
                    .concat(App.groups.fits ? [{key: "groups", text: qsTr("My groups")}] : [])
                current: App.asYesNo ? "yes" : App.asGroups ? "groups" : "time"
                onChosen: key => {
                    if (key === "groups" && !App.groups.made)
                        header.groupsWanted() // the first time, there is something to set up
                    else if (key === "groups")
                        App.asGroups = true
                    else if (key === "yes")
                        App.asYesNo = true
                    else if (App.asGroups)
                        App.asGroups = false
                    else
                        App.asYesNo = false
                }
            }
            Segments {
                visible: header.width >= 960
                options: header.ranges
                current: App.memory.days
                onChosen: days => App.memory.days = days
            }
            PushButton {
                id: range
                visible: header.width < 960
                height: 44
                leftPadding: header.isNarrow ? 8 : 16
                font.pixelSize: header.isNarrow ? 15 : 16
                text: (header.ranges.find(one => one.key === App.memory.days)?.text ?? "") + " \u25be"
                Accessible.name: qsTr("Time range: %1").arg(text.slice(0, -2))
                onClicked: rangeMenu.opened ? rangeMenu.close() : rangeMenu.open()
                ActionMenu {
                    id: rangeMenu
                    options: header.ranges
                    current: App.memory.days
                    onChosen: days => App.memory.days = days
                }
            }
            Segments {
                visible: !header.isNarrow && App.asYesNo
                options: [{key: true, text: qsTr("Alike")}, {key: false, text: qsTr("By date")}]
                current: App.yesNo.grouped
                onChosen: grouped => App.yesNo.grouped = grouped
            }
        }
        PushButton {
            visible: !header.isNarrow
            anchors.right: parent.right
            width: 44
            height: 44
            leftPadding: 0
            text: "?"
            Accessible.name: qsTr("How to read this chart")
            onClicked: header.helpWanted()
        }
    }
}
