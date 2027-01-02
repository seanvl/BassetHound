// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Logging an entry by hand: what is logged most takes one tap, and everything else is in a list.
Page {
    id: page

    readonly property string showing: App.log.showing
    readonly property var things: App.log.things
    readonly property var thing: things.find(thing => thing.key === showing)
    readonly property bool isHome: showing === "" && things.length > 0
    readonly property bool isNarrow: width < 700
    readonly property bool hasSide: isHome && width >= 1000 // the list beside the rest
    readonly property var lead: things.find(thing => thing.leads)
    readonly property var taps: things.filter(thing => thing.oneTap && !thing.leads)
    // These show their answers right here. The others are tiles.
    readonly property var asked: taps.filter(thing => ["levels", "scale", "number"].includes(thing.way)
        || (thing.way === "words" && !thing.isMedication))
    readonly property var answered: taps.filter(thing => thing.way === "yesno")
    readonly property var tiles: taps.filter(thing => !asked.includes(thing) && !answered.includes(thing))
    readonly property bool needsWhen: isHome || showing === "new" || things.length === 0
        || (thing !== undefined && thing.way !== "span")
    property string pending: "" // what was tapped for the one that is showing
    readonly property string message: App.log.saved.text ?? (isHome ? App.memory.message : "")

    widest: isHome ? 1340 : 760
    covered: toast.visible ? toast.height + 12 : 0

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
    // Whether the date and time are right. Nothing is saved before.
    function ready() {
        const isRight = App.log.dateError === "" && App.log.timeError === ""
        if (!isRight)
            whenSheet.open()
        return isRight
    }
    function log(thing, value) {
        if (!ready())
            return
        const key = thing.key
        if (thing.warns && showing !== key) {
            pending = value
            App.log.showing = key
        } else if (App.log.log(key, value)) {
            if (showing !== "")
                back()
        } else if (showing === "" && App.log.conflict.name === undefined) {
            App.log.showing = "" // what is wrong stands next to it
        }
    }
    function show(key) {
        pending = ""
        App.log.showing = key
    }
    onShowingChanged: contentY = 0

    Binding {
        target: App.logList
        property: "folds"
        value: page.width < 1000
    }

    component Heading: Words {
        font { pixelSize: 18; weight: Font.Bold }
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    component Everything: Column {
        id: everything
        property bool inUse: true
        visible: inUse
        Search {
            visible: App.logList.total > 8
            width: parent.width
            placeholderText: qsTr("Find one of %1").arg(App.logList.total)
            text: App.logList.search
            onTextEdited: App.logList.search = text
        }
        Words {
            visible: App.logList.search !== "" && App.logList.found === 0
            quiet: true
            topPadding: 10
            text: qsTr("Nothing here has that in its name.")
        }
        Repeater {
            model: everything.inUse ? App.logList : null
            ManageRow {
                required property var model
                width: everything.width
                text: model.name
                count: model.count
                level: model.level
                group: model.group
                fold: model.fold
                isMore: model.isMore
                onClicked: model.group !== "" ? App.logList.toggle(model.group) : page.show(model.key)
            }
        }
    }

    Item {
        width: parent.width
        height: 44
        PushButton {
            id: backButton
            look: "link"
            underlined: false
            height: 44
            width: page.isNarrow ? 32 : implicitWidth
            font.pixelSize: page.isNarrow ? 26 : 16
            readonly property string place: App.log.fromEntries ? qsTr("Entries") : page.showing !== "" ? qsTr("Log")
                : App.hasData ? qsTr("Chart") : qsTr("Back")
            text: page.isNarrow ? "\u2039" : "\u2039 " + place
            Accessible.name: qsTr("Back: %1").arg(place)
            onClicked: page.back()
        }
        Title {
            anchors { left: backButton.right; leftMargin: page.isNarrow ? 0 : 14; right: when.visible ? when.left : parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            text: page.showing === "new" ? qsTr("Something new") : page.showing === "span" ? qsTr("A span of dates")
                : page.showing === "tap" ? qsTr("Tap to log")
                : page.thing ? page.thing.name : qsTr("Log")
            font.pixelSize: page.isNarrow ? (page.showing === "" ? 24 : 20) : 26
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        PushButton {
            id: when
            readonly property bool isWrong: App.log.dateError !== "" || App.log.timeError !== ""
            visible: page.needsWhen
            anchors.right: parent.right
            height: 44
            leftPadding: 12
            font.pixelSize: page.isNarrow ? 15 : 16
            // What is not for now stands out, because it stays for the next entry too.
            chosen: !App.log.isNow && !isWrong
            ink: isWrong ? Theme.error : chosen ? Theme.back : Theme.ink
            text: ((page.width < 360 || (page.isNarrow && page.showing !== "")) && App.log.isNow ? qsTr("Now") : words) + " \u25be"
            Accessible.name: qsTr("When: %1").arg(words)
            onClicked: whenSheet.open()

            property string words: App.log.whenText()
            Connections {
                target: App.log
                function onWhenChanged() { when.words = App.log.whenText() }
            }
            Timer {
                interval: 5000
                repeat: true
                running: App.log.isNow
                onTriggered: when.words = App.log.whenText()
            }
        }
    }

    Card {
        visible: page.isHome && App.memory.open.length > 0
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
    Row {
        visible: page.isHome
        width: parent.width
        spacing: 32
        Column {
            id: main
            width: parent.width - (page.hasSide ? side.width + parent.spacing : 0)
            spacing: 20

            Column {
                visible: page.lead !== undefined
                width: parent.width
                spacing: 8
                Heading { text: page.lead?.name ?? "" }
                EntryInput {
                    width: parent.width
                    isShort: true
                    name: page.lead?.name ?? ""
                    way: page.lead?.way ?? ""
                    yes: page.lead?.yes ?? ""
                    no: page.lead?.no ?? ""
                    options: page.lead?.options ?? []
                    unit: page.lead?.unit ?? ""
                    error: page.lead?.error ?? ""
                    onGiven: value => page.log(page.lead, value)
                }
            }
            Repeater {
                model: page.asked.length
                Column {
                    id: one
                    required property int index
                    readonly property var thing: page.asked[index] ?? ({ key: "", name: "", way: "", options: [], usual: 0, unit: "", error: "", warns: false })
                    width: main.width
                    spacing: 8
                    Heading { text: one.thing.name }
                    EntryInput {
                        width: parent.width
                        isShort: true
                        name: one.thing.name
                        way: one.thing.way
                        options: one.thing.options
                        usual: one.thing.usual
                        unit: one.thing.unit
                        error: one.thing.error
                        onGiven: value => page.log(one.thing, value)
                        onMoreWanted: page.show(one.thing.key)
                    }
                }
            }
            Column {
                width: parent.width
                spacing: 8
                Item {
                    width: parent.width
                    height: 44
                    Heading {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Tap to log")
                    }
                    PushButton {
                        anchors.right: parent.right
                        look: "link"
                        underlined: false
                        ink: Theme.ink
                        height: 44
                        text: page.isNarrow ? qsTr("Choose") : qsTr("Choose what is here")
                        Accessible.name: qsTr("Choose what is here")
                        onClicked: page.show("tap")
                    }
                }
                Words {
                    visible: page.answered.length + page.tiles.length === 0
                    quiet: true
                    text: qsTr("Choose what you log most, and it takes one tap.")
                }
                Repeater {
                    model: page.answered.length
                    Rectangle {
                        id: yesNo
                        required property int index
                        readonly property var thing: page.answered[index] ?? ({ key: "", name: "", yes: "", no: "", last: "", error: "", warns: false })
                        // On a phone, long answers go below the name.
                        readonly property bool isRow: choices.implicitWidth + 150 < width
                        width: main.width
                        height: isRow ? 62 : texts.height + choices.height + 26
                        radius: 14
                        color: Theme.soft
                        Column {
                            id: texts
                            x: 14
                            y: yesNo.isRow ? (parent.height - height) / 2 : 9
                            width: parent.width - 28 - (yesNo.isRow ? choices.width + 10 : 0)
                            Words {
                                text: yesNo.thing.name
                                wrapMode: Text.NoWrap
                                elide: Text.ElideRight
                                font.weight: Font.DemiBold
                            }
                            Words {
                                visible: text !== ""
                                quiet: yesNo.thing.error === ""
                                text: yesNo.thing.error !== "" ? yesNo.thing.error : yesNo.thing.last
                                wrapMode: Text.NoWrap
                                elide: Text.ElideRight
                                font.pixelSize: 14
                            }
                        }
                        Row {
                            id: choices
                            x: yesNo.isRow ? parent.width - width - 8 : 14
                            y: yesNo.isRow ? (parent.height - height) / 2 : parent.height - height - 9
                            spacing: 8
                            Repeater {
                                model: [["yes", yesNo.thing.yes], ["no", yesNo.thing.no]]
                                PushButton {
                                    required property var modelData
                                    fill: Theme.back
                                    text: modelData[1]
                                    Accessible.name: qsTr("%1: %2").arg(yesNo.thing.name).arg(modelData[1])
                                    onClicked: page.log(yesNo.thing, modelData[0])
                                }
                            }
                        }
                    }
                }
                Grid {
                    id: grid
                    width: parent.width
                    columns: page.isNarrow || page.hasSide ? 2 : 3
                    spacing: 8
                    readonly property real tallest: {
                        let most = 62
                        for (let i = 0; i < tileItems.count; ++i)
                            most = Math.max(most, tileItems.itemAt(i)?.implicitHeight ?? 0)
                        return most
                    }
                    Repeater {
                        id: tileItems
                        model: page.tiles.length
                        LogTile {
                            required property int index
                            readonly property var thing: page.tiles[index] ?? ({ key: "", name: "", way: "", last: "", day: "", today: "", error: "", warns: false })
                            readonly property bool isCount: thing.way === "count"
                            width: (grid.width - (grid.columns - 1) * grid.spacing) / grid.columns
                            height: grid.tallest
                            text: thing.name
                            about: thing.error !== "" ? thing.error : isCount ? thing.today
                                : thing.day !== "" ? qsTr("Last: %1").arg(thing.day) : ""
                            mark: isCount ? "+1" : ""
                            Accessible.description: isCount ? qsTr("Add one") : ""
                            onClicked: isCount ? page.log(thing, "1") : page.show(thing.key)
                        }
                    }
                }
            }
            Everything {
                inUse: page.isHome && !page.hasSide
                width: parent.width
            }
            Column {
                width: parent.width
                spacing: 8
                Heading { text: qsTr("New") }
                Grid {
                    id: news
                    width: parent.width
                    columns: page.isNarrow ? 1 : 3
                    spacing: 8
                    Repeater {
                        model: [{key: "new", text: qsTr("Something new"), about: qsTr("Such as a headache or a walk")},
                            {key: "span", text: qsTr("A span of dates"), about: qsTr("Such as a trip or a cold")},
                            {key: "memory", text: qsTr("From memory"), about: qsTr("You have no records of it")}]
                        LogTile {
                            required property var modelData
                            width: (news.width - (news.columns - 1) * news.spacing) / news.columns
                            text: modelData.text
                            about: modelData.about
                            onClicked: modelData.key === "memory" ? App.memory.add("log") : page.show(modelData.key)
                        }
                    }
                }
            }
        }
        Column {
            id: side
            visible: page.hasSide
            width: 392
            spacing: 8
            Heading { text: qsTr("Everything you track") }
            Everything {
                inUse: page.hasSide
                width: parent.width
            }
        }
    }

    Loader {
        active: page.showing === "new" || page.things.length === 0
        visible: active
        width: parent.width
        sourceComponent: NewThingCard { ready: page.ready }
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
            thing: page.thing ?? ({ key: "", name: "", way: "", yes: "", no: "", options: [], usual: 0, unit: "", last: "", error: "",
                ways: [], source: "", warns: false, savable: false, saves: false })
            pending: page.pending
            onGiven: value => page.log(thing, value)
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

    // Stays in sight, wherever the tap was.
    Rectangle {
        id: toast
        parent: page
        visible: page.message !== ""
        anchors { bottom: parent.bottom; bottomMargin: Math.max(12, page.bottomEdge); horizontalCenter: parent.horizontalCenter }
        width: Math.min(560, page.width - 2 * page.margin)
        height: Math.max(56, said.height + 20)
        radius: 16
        color: Theme.ink
        Words {
            id: said
            anchors { left: parent.left; leftMargin: 16; right: undo.visible ? undo.left : parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            text: page.message
            color: Theme.back
            font.weight: Font.DemiBold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        PushButton {
            id: undo
            visible: App.log.saved.canUndo ?? false
            anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
            look: "link"
            ink: Theme.back
            text: qsTr("Undo")
            onClicked: App.log.undo()
        }
    }

    Sheet {
        id: whenSheet
        title: qsTr("When was it?")
        closeText: qsTr("Done")
        LogWhen { width: parent.width }
        Words {
            visible: !App.log.isNow
            quiet: true
            text: qsTr("It stays for everything you log until you leave this screen.")
        }
    }

    Sheet {
        id: conflict
        title: (conflict.adds ? qsTr("Add it to what is there?") : qsTr("%1 already has an entry for that time")
                                                                         .arg(conflict.found.name ?? ""))
        readonly property var found: App.log.conflict
        readonly property bool adds: found.adds ?? false
        visible: found.name !== undefined
        onClosed: App.log.settle(false)
        Words {
            text: (conflict.adds ? qsTr("%1 already has %2 for %3. Is %4 on top of that, or instead of it?")
                                       .arg(conflict.found.name ?? "").arg(conflict.found.old ?? "")
                                       .arg(conflict.found.when ?? "").arg(conflict.found.new ?? "")
                                 : qsTr("For %1 it says %2. Which one do you want to keep?")
                                       .arg(conflict.found.when ?? "").arg(conflict.found.old ?? ""))
        }

        footer: [
            PushButton {
                visible: conflict.adds
                look: "main"
                height: 46
                font.pixelSize: 16
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Add it, which makes %1").arg(conflict.found.together ?? "")
                onClicked: App.log.addToDay()
            },
            PushButton {
                visible: conflict.adds
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Replace it with %1").arg(conflict.found.new ?? "")
                onClicked: App.log.settle(true)
            },
            PushButton {
                visible: conflict.adds
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Don't save %1").arg(conflict.found.new ?? "")
                onClicked: App.log.settle(false)
            },
            PushButton {
                visible: !conflict.adds
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Keep %1").arg(conflict.found.old ?? "")
                onClicked: App.log.settle(false)
            },
            PushButton {
                visible: !conflict.adds
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Change it to %1").arg(conflict.found.new ?? "")
                onClicked: App.log.settle(true)
            }
        ]
    }
}
