// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What there is to know and to change about one thing that the project holds. A change is saved
// right away, and a text when the user is done with it.
Column {
    id: details

    readonly property var facts: App.dataList.details
    readonly property var column: App.dataList.column
    readonly property int row: facts.row ?? -1
    readonly property string key: column.key ?? ""
    readonly property int kind: column.kind ?? 1
    readonly property var doses: column.doses ?? ({})
    readonly property bool isMood: kind === 0
    readonly property bool isNumber: kind === 1
    readonly property bool isLeftOut: kind === 5
    readonly property bool isMedication: kind === 6
    readonly property bool isSettled: (column.wasMedication ?? false) || (column.isSpan ?? false) // how it is read
    // A health app keeps moods as numbers from -1 to 1, which say little to a person.
    readonly property bool isPlain: column.low === "-1" && column.high === "1"
    readonly property real half: width < 560 ? width : (width - 12) / 2
    // What My data says about it.
    readonly property var held: App.myData.items.find(item => item.key === key) ?? ({})
    // These are in the order that the app keeps them in.
    readonly property var kindNames: [qsTr("Mood"), qsTr("Number"), qsTr("Yes or no"),
        qsTr("Category"), qsTr("Note"), "", qsTr("Medication")]
    readonly property var combineNames: kind === 2 && !(column.combines ?? []).includes(0)
        ? ["", "", qsTr("The first answer"), qsTr("The last answer"), qsTr("Yes if any was yes"), qsTr("Yes only if all were")]
        : [qsTr("Their average"), qsTr("Their total"), qsTr("The first"), qsTr("The last"), qsTr("The highest"), qsTr("The lowest")]
    signal leaving(var go) // calls it once it is safe to leave the screen

    spacing: 14

    // Changes something in the column, and saves it.
    function change(what) {
        what(App.tidy.columns)
        App.saveData()
    }

    Item {
        width: parent.width
        height: Math.max(44, title.height)
        Words {
            id: title
            anchors { left: parent.left; right: shown.visible ? shown.left : parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            text: details.column.name || qsTr("(no name)")
            font { pixelSize: 24; weight: Font.ExtraBold }
            lineHeight: 1.1
            maximumLineCount: 3
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        SwitchRow {
            id: shown
            visible: (details.facts.canShow ?? false) && !details.isLeftOut
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            width: implicitWidth
            lined: false
            text: qsTr("On the chart")
            on: details.facts.on ?? false
            onClicked: {
                if (App.saveData())
                    on ? App.removeLayer(details.facts.layer) : App.addLayer(details.facts.layer)
            }
        }
    }
    Column {
        width: parent.width
        spacing: 2
        Words { text: details.facts.about ?? "" }
        Words {
            visible: text !== ""
            quiet: true
            text: [details.facts.isMain ? qsTr("The chart opens on it.") : "",
                   details.facts.archived ? qsTr("Archived in Apple Health.") : "",
                   details.column.isSpan ? qsTr("Spans of dates. Every day in one counts as a yes.")
                   : details.column.wasMedication ? qsTr("Counted by the day. It came in as a medication.")
                   : details.isMedication ? (details.doses.text ?? "") : ""].filter(part => part !== "").join(" ")
        }
        Words {
            visible: text !== "" // such as what had to come off the chart
            text: App.layerList.message
            font.weight: Font.DemiBold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
    }
    PushButton {
        visible: details.isLeftOut
        text: qsTr("Bring it back")
        onClicked: details.change(columns => columns.setLeftOut(details.row, false))
    }
    Field {
        id: named
        visible: !details.isLeftOut
        width: parent.width
        label: qsTr("Name")
        text: details.column.name ?? ""
        error: details.column.nameError ?? ""
        onEdited: text => App.tidy.columns.setName(details.row, text)
        input.onEditingFinished: App.saveData()
    }
    Column {
        visible: details.isMedication && (details.doses.count ?? 0) > 1
        width: parent.width
        spacing: 4
        Words {
            quiet: true
            text: qsTr("Show it")
            font.pixelSize: 14
        }
        Segments {
            size: details.width < 300 ? 14 : 16
            options: [{key: false, text: qsTr("Keep together")}, {key: true, text: qsTr("Separate by dose")}]
            current: details.column.byDose ?? false
            onChosen: byDose => details.change(columns => columns.setByDose(details.row, byDose))
        }
    }
    Choice {
        visible: details.isMedication && (details.doses.unmarked ?? 0) > 0
        width: details.half
        label: details.doses.unmarked === 1 ? qsTr("1 day has no record. What was it?")
                                            : qsTr("%1 days have no record. What were they?").arg(details.doses.unmarked ?? 0)
        options: [qsTr("I don't know"), qsTr("Taken"), qsTr("Skipped")]
        current: details.column.unmarked ?? 0
        onChosen: index => details.change(columns => columns.setUnmarked(details.row, index))
    }
    Choice {
        visible: !details.isLeftOut && (details.column.emptyDays ?? 0) > 0
        width: details.half
        label: details.column.emptyDays === 1 ? qsTr("1 day has no entry. What was it?")
                                              : qsTr("%1 days have no entry. What were they?").arg(details.column.emptyDays ?? 0)
        options: [qsTr("I don't know"), details.isNumber ? qsTr("None") : qsTr("No")]
        current: details.column.unmarked === 2 ? 1 : 0
        onChosen: index => details.change(columns => columns.setUnmarked(details.row, index === 1 ? 2 : 0))
    }
    Column {
        visible: details.isMood || details.isNumber
        width: parent.width
        spacing: 4
        Words {
            quiet: true
            text: qsTr("Show it as")
            font.pixelSize: 14
        }
        Segments {
            size: details.width < 300 ? 14 : 16
            side: details.width < 340 ? 9 : 14
            options: [{key: false, text: details.isMood ? qsTr("Its own scale") : qsTr("Its numbers")},
                      {key: true, text: details.isMood ? qsTr("Good or rough days") : qsTr("Yes or no")}]
            current: details.column.asYesNo ?? false
            onChosen: asYesNo => details.change(columns => columns.setAsYesNo(details.row, asYesNo))
        }
    }
    Choice {
        visible: !details.isSettled && (details.isMood || details.isNumber || details.kind === 2)
        width: details.half
        label: qsTr("Several on one day become")
        options: (details.column.combines ?? []).map(way => details.combineNames[way])
        current: (details.column.combines ?? []).indexOf(details.column.combine)
        onChosen: index => details.change(columns => columns.setCombine(details.row, details.column.combines[index]))
    }

    Column {
        width: parent.width
        PushButton {
            width: parent.width
            height: 48
            look: "link"
            underlined: false
            ink: Theme.ink
            text: qsTr("See or correct entries")
            onClicked: details.leaving(() => App.showEntries(details.key))
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            Chevron { anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } }
        }
        Fold {
            visible: details.isMedication && (details.doses.spans ?? []).length > 0
            title: qsTr("When the dose changed")
            Words {
                quiet: true
                text: (details.doses.spans ?? []).join("\n")
            }
        }
        PushButton {
            visible: (details.facts.canBeMain ?? false) && !details.facts.isMain
            width: parent.width
            height: 48
            look: "link"
            underlined: false
            ink: Theme.ink
            text: qsTr("Open the chart on this")
            onClicked: {
                App.tidy.mainKey = details.key
                App.saveData()
            }
            Rectangle { width: parent.width; height: 1; color: Theme.line }
        }
        SwitchRow {
            visible: (details.held.others ?? "") === ""
            text: qsTr("Only this project may use it")
            on: (details.held.onlyIn ?? "") !== ""
            onClicked: {
                if (App.saveData())
                    App.setOnlyHere(details.key, !on)
            }
        }
        Fold {
            id: rare
            visible: !details.isLeftOut && (details.isMedication || (details.column.wasMedication ?? false)
                || (!details.isSettled && (!details.facts.isHealth || details.isNumber || (details.isMood && !details.isPlain))))
            title: qsTr("Less common")
            // What is wrong in there has to be seen.
            isOpen: (details.column.scaleError ?? "") !== ""
            Choice {
                visible: !details.isSettled && !details.facts.isHealth
                width: details.half
                label: qsTr("Treat it as")
                options: (details.column.kinds ?? []).map(kind => details.kindNames[kind])
                current: (details.column.kinds ?? []).indexOf(details.kind)
                onChosen: index => details.change(columns => columns.setKind(details.row, details.column.kinds[index]))
            }
            Field {
                visible: details.isNumber && !details.isSettled
                width: details.half
                label: qsTr("Unit (optional)")
                placeholder: qsTr("Such as hours or kg")
                text: details.column.unit ?? ""
                onEdited: text => App.tidy.columns.setUnit(details.row, text)
                input.onEditingFinished: App.saveData()
            }
            Field {
                id: lowest
                visible: details.isMood && !details.isPlain
                width: details.half
                label: qsTr("Number that means Very Unpleasant")
                hints: Qt.ImhFormattedNumbersOnly
                text: details.column.low ?? ""
                onEdited: App.tidy.columns.setScale(details.row, lowest.text, highest.text)
                input.onEditingFinished: App.saveData()
            }
            Field {
                id: highest
                visible: details.isMood && !details.isPlain
                width: details.half
                label: qsTr("Number that means Very Pleasant")
                hints: Qt.ImhFormattedNumbersOnly
                text: details.column.high ?? ""
                onEdited: App.tidy.columns.setScale(details.row, lowest.text, highest.text)
                input.onEditingFinished: App.saveData()
            }
            ErrorText { text: details.isMood ? details.column.scaleError ?? "" : "" }
            PushButton {
                visible: details.isMedication
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("This isn't a medication")
                onClicked: if (App.saveData()) count.openFor(details.key, details.column.name)
            }
            PushButton {
                visible: details.column.wasMedication ?? false
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Make it a medication again")
                onClicked: if (App.saveData()) App.makeMedication(details.key)
            }
        }
        Rectangle { width: parent.width; height: 1; color: Theme.line }
    }
    ErrorText { text: App.tidy.error }
    Words {
        visible: (details.held.others ?? "") !== ""
        quiet: true
        text: qsTr("%1 uses it too. Its name, unit, kind and entries are the same there.").arg(details.held.others ?? "")
    }
    Flow {
        width: parent.width
        spacing: 10
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            text: details.width < 440 ? qsTr("Take it out") : qsTr("Take it out of this project")
            Accessible.name: qsTr("Take %1 out of this project").arg(details.column.name ?? "")
            onClicked: if (App.saveData()) remove.ask(details.key, details.column.name)
        }
        PushButton {
            text: qsTr("Delete for good…")
            Accessible.name: qsTr("Delete %1 for good").arg(details.column.name ?? "")
            onClicked: if (App.saveData()) App.askToDelete(details.key)
        }
    }
    Words {
        quiet: true
        font.pixelSize: 14
        text: qsTr("Taking it out keeps it in My data.")
    }

    CountDialog { id: count }
    AskDialog {
        id: remove
        property string key
        property string name
        function ask(key, name) {
            remove.key = key
            remove.name = name === "" ? qsTr("(no name)") : name
            open()
        }
        heading: qsTr("Take %1 out of this project?").arg(name)
        body: qsTr("Nothing is deleted. It stays in My data, and you can use it again with Import data. How this "
                 + "project shows it now is forgotten.")
        action: qsTr("Take it out")
        onAgreed: App.takeOut(key)
    }
}
