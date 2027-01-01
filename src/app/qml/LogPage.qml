// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// First what to log, and then its own screen, so that nobody has to look for it in a long
// list of answers.
Page {
    id: page

    readonly property int few: 8
    property bool all: false
    readonly property string showing: App.log.showing
    readonly property var things: App.log.things
    readonly property var thing: things.find(thing => thing.key === showing)

    function back() {
        if (App.log.fromEntries)
            App.showEntries(showing)
        else if (showing !== "")
            App.log.showing = ""
        else if (App.hasData)
            App.showChart()
        else
            App.showImport()
    }
    onShowingChanged: contentY = 0

    PushButton {
        look: "link"
        text: "\u2039 " + (App.log.fromEntries ? qsTr("Entries") : page.showing !== "" ? qsTr("Log a new entry")
            : App.hasData ? qsTr("Chart") : qsTr("Back"))
        onClicked: page.back()
    }
    Title {
        text: page.showing === "new" ? qsTr("Something new") : page.showing === "span" ? qsTr("A span of dates")
            : page.showing === "tap" ? qsTr("One-tap items")
            : page.thing ? page.thing.name : qsTr("Log a new entry")
    }
    Row {
        id: saved
        visible: App.log.saved.text !== undefined
        width: parent.width
        spacing: 12
        Words {
            width: Math.min(implicitWidth, parent.width - (undo.visible ? undo.width + 12 : 0))
            anchors.verticalCenter: parent.verticalCenter
            text: App.log.saved.text ?? ""
            font.weight: Font.Bold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        PushButton {
            id: undo
            visible: App.log.saved.canUndo ?? false
            look: "link"
            text: qsTr("Undo")
            onClicked: App.log.undo()
        }
    }

    Words {
        visible: page.showing === "" && App.memory.message !== ""
        text: App.memory.message
        font.weight: Font.Bold
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    Card {
        visible: page.showing === "" && App.memory.open.length > 0
        Words {
            text: qsTr("Is this still true?")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Repeater {
            model: App.memory.open
            Column {
                id: asked
                required property var modelData
                width: parent.width
                spacing: 6
                Words {
                    text: asked.modelData.text
                    font.weight: Font.Bold
                }
                MemoryTag {}
                Words {
                    quiet: true
                    font.pixelSize: 14
                    text: qsTr("Since %1. You last said so on %2.").arg(asked.modelData.since).arg(asked.modelData.day)
                }
                Flow {
                    width: parent.width
                    spacing: 10
                    PushButton {
                        text: qsTr("Still true")
                        onClicked: App.memory.stillTrue(asked.modelData.key)
                    }
                    PushButton {
                        text: qsTr("It ended")
                        onClicked: App.memory.ended(asked.modelData.key)
                    }
                }
            }
        }
    }
    LogTaps {
        visible: page.showing === "" && page.things.length > 0
        things: page.things.filter(thing => thing.oneTap)
    }
    Card {
        visible: page.showing === "" && page.things.length > 0
        Words {
            text: qsTr("Something you already track")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Column {
            width: parent.width
            Repeater {
                model: page.all ? page.things : page.things.slice(0, page.few)
                PushButton {
                    required property var modelData
                    width: parent.width
                    look: "link"
                    underlined: false
                    ink: Theme.ink
                    text: modelData.name
                    hint: modelData.source === "" ? modelData.last : qsTr("From %1").arg(modelData.source)
                    onClicked: App.log.showing = modelData.key
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                }
            }
        }
        PushButton {
            visible: !page.all && page.things.length > page.few
            text: qsTr("Show all %1").arg(page.things.length)
            onClicked: page.all = true
        }
    }
    Card {
        visible: page.showing === "" && page.things.length > 0
        Words {
            text: qsTr("Something new")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("Such as a headache, a walk or how you slept.")
        }
        PushButton {
            text: qsTr("Start something new")
            onClicked: App.log.showing = "new"
        }
        PushButton {
            text: qsTr("Add a span of dates")
            hint: qsTr("Such as a trip, a project or a cold")
            onClicked: App.log.showing = "span"
        }
        PushButton {
            text: qsTr("Something from memory")
            hint: qsTr("You have no records of it")
            onClicked: App.memory.add("log")
        }
    }

    Loader {
        active: page.showing === "new" || page.things.length === 0
        visible: active
        width: parent.width
        sourceComponent: Column {
            spacing: 14
            LogWhen { width: parent.width }
            NewThingCard {}
        }
    }
    Loader {
        active: page.showing === "span"
        visible: active
        width: parent.width
        sourceComponent: SpanInput { onDone: page.back() }
    }
    Loader {
        active: page.thing !== undefined && page.thing.way === "span"
        visible: active
        width: parent.width
        sourceComponent: SpanInput {
            key: page.thing?.key ?? ""
            openSince: page.thing?.openSince ?? ""
            onDone: page.back()
        }
    }
    Loader {
        active: page.thing !== undefined && page.thing.way !== "span"
        visible: active
        width: parent.width
        sourceComponent: LogThing {
            thing: page.thing ?? ({ key: "", name: "", way: "", yes: "", no: "", options: [], unit: "", last: "", error: "",
                ways: [], source: "", warns: false, savable: false, saves: false })
            onDone: page.back()
        }
    }

    Card {
        visible: page.showing === "tap"
        Words {
            quiet: true
            text: qsTr("Pick what you log most. It comes first when you log.")
        }
        Repeater {
            model: page.showing === "tap" ? page.things.length : 0
            Tick {
                required property int index
                text: page.things[index]?.name ?? ""
                checked: page.things[index]?.oneTap ?? false
                onToggled: App.log.setOneTap(page.things[index].key, checked)
            }
        }
    }
    PushButton {
        visible: page.showing === "tap"
        look: "main"
        text: qsTr("Done")
        onClicked: page.back()
    }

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
