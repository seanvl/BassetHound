// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Logging by hand. Every answer is saved at once.
Page {
    id: page

    readonly property int few: 8
    property bool all: false
    readonly property int count: App.log.things.length

    PushButton {
        look: "link"
        text: "\u2039 " + App.projectName
        Accessible.name: qsTr("Back to projects. This project is %1.").arg(App.projectName)
        width: Math.min(implicitWidth, parent.width)
        onClicked: App.showProjects()
    }
    Item {
        width: parent.width
        height: Math.max(title.height, done.height)
        Title {
            id: title
            width: parent.width - done.width - 12
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Log")
        }
        PushButton {
            id: done
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            text: App.hasData ? qsTr("See the chart") : qsTr("Back")
            onClicked: App.hasData ? App.showChart() : App.showImport()
        }
    }

    // When it was. The time follows the clock until someone changes it.
    Rectangle {
        width: parent.width
        height: when.height + 32
        radius: 20
        color: Theme.dateFill
        border { width: 1.5; color: Theme.dateLine }
        Column {
            id: when
            x: 18
            y: 16
            width: parent.width - 36
            spacing: 8
            Row {
                width: parent.width
                spacing: 12
                Field {
                    id: date
                    width: (parent.width - 12) / 2
                    label: qsTr("Date")
                    error: App.log.dateError
                    onEdited: App.log.setWhen(date.text, time.text)
                }
                Field {
                    id: time
                    width: (parent.width - 12) / 2
                    label: qsTr("Time")
                    placeholder: qsTr("The whole day")
                    error: App.log.timeError
                    onEdited: App.log.setWhen(date.text, time.text)
                }
            }
            Flow {
                width: parent.width
                spacing: 18
                PushButton {
                    look: "link"
                    visible: !App.log.isNow || App.log.dateError !== "" || App.log.timeError !== ""
                    text: qsTr("Use the time now")
                    onClicked: {
                        App.log.useNow()
                        page.showWhen()
                    }
                }
                PushButton {
                    look: "link"
                    visible: time.text !== ""
                    text: qsTr("Make it the whole day")
                    onClicked: {
                        time.text = ""
                        App.log.setWhen(date.text, "")
                    }
                }
            }
        }
    }
    function showWhen() {
        date.text = App.log.date
        time.text = App.log.time
    }
    Component.onCompleted: showWhen()
    Timer {
        interval: 5000
        repeat: true
        running: App.log.isNow && App.log.dateError === "" && App.log.timeError === ""
        onTriggered: page.showWhen()
    }

    Repeater {
        model: page.all ? page.count : Math.min(page.count, page.few)
        LogCard {
            required property int index
            thing: App.log.things[index] ?? { key: "", name: "", way: "yesno", yes: "", no: "", options: [], unit: "",
                last: "", error: "", saved: "", canUndo: false, ways: [] }
            onEntriesAsked: App.showEntries(thing.key)
        }
    }
    PushButton {
        visible: !page.all && page.count > page.few
        text: qsTr("Show all %1").arg(page.count)
        onClicked: page.all = true
    }
    NewThingCard {}

    Sheet {
        id: conflict
        readonly property var found: App.log.conflict
        readonly property bool adds: found.adds ?? false
        visible: found.name !== undefined
        onClosed: App.log.settle(false)
        Words {
            text: (conflict.adds ? qsTr("Add it to what is there?") : qsTr("%1 already has an entry for that time")
                                                                         .arg(conflict.found.name ?? ""))
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Words {
            text: (conflict.adds ? qsTr("%1 already has %2 for %3. Is %4 on top of that, or instead of it?")
                                       .arg(conflict.found.name ?? "").arg(conflict.found.old ?? "")
                                       .arg(conflict.found.when ?? "").arg(conflict.found.new ?? "")
                                 : qsTr("For %1 it says %2. Which one do you want to keep?")
                                       .arg(conflict.found.when ?? "").arg(conflict.found.old ?? ""))
        }
        PushButton {
            visible: conflict.adds
            look: "main"
            width: parent.width
            text: qsTr("Add it, which makes %1").arg(conflict.found.together ?? "")
            onClicked: App.log.addToDay()
        }
        PushButton {
            visible: conflict.adds
            width: parent.width
            text: qsTr("Replace it with %1").arg(conflict.found.new ?? "")
            onClicked: App.log.settle(true)
        }
        PushButton {
            visible: conflict.adds
            width: parent.width
            text: qsTr("Don't save %1").arg(conflict.found.new ?? "")
            onClicked: App.log.settle(false)
        }
        PushButton {
            visible: !conflict.adds
            width: parent.width
            text: qsTr("Keep %1").arg(conflict.found.old ?? "")
            onClicked: App.log.settle(false)
        }
        PushButton {
            visible: !conflict.adds
            width: parent.width
            text: qsTr("Change it to %1").arg(conflict.found.new ?? "")
            onClicked: App.log.settle(true)
        }
    }
}
