// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Everything the project holds as one list, with the settings of the one that is picked beside
// it. On a narrow screen, those take the place of the list.
Item {
    id: page

    property real bottomEdge: 0
    readonly property bool isNarrow: width < 700
    readonly property bool showsOne: isNarrow && App.dataList.hasPicked
    readonly property real margin: isNarrow ? 16 : 24
    readonly property real wide: Math.min(1340, width - 2 * margin)
    readonly property real edge: (width - wide) / 2

    // Goes on once what was typed is saved. Something to correct first is marked in red.
    function leave(go) {
        if (App.saveData())
            go()
    }
    function back() {
        if (showsOne)
            leave(() => App.dataList.picked = "")
        else
            App.closeData()
    }
    function act(what) {
        if (what === "memory")
            leave(() => App.memory.add("data"))
        else if (what === "import")
            leave(() => App.showImport())
        else
            help.open()
    }

    // On a phone the app can be closed for good while it is in the background.
    Connections {
        target: Qt.application
        function onStateChanged() {
            if (Qt.application.state !== Qt.ApplicationActive)
                App.saveData()
        }
    }

    Item {
        id: header
        x: page.edge
        y: page.isNarrow ? 12 : 20
        width: page.wide
        height: 44
        PushButton {
            id: backButton
            look: "link"
            underlined: false
            height: 44
            width: page.isNarrow ? 32 : implicitWidth
            font.pixelSize: page.isNarrow ? 26 : 16
            text: page.isNarrow ? "\u2039" : "\u2039 " + qsTr("Chart")
            Accessible.name: page.showsOne ? qsTr("Back to the list") : qsTr("Back to the chart")
            onClicked: page.back()
        }
        Title {
            anchors { left: backButton.right; leftMargin: page.isNarrow ? 0 : 14; right: buttons.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            text: qsTr("Manage data")
            font.pixelSize: page.isNarrow ? 24 : 26
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Row {
            id: buttons
            anchors.right: parent.right
            spacing: 8
            PushButton {
                visible: !page.isNarrow
                height: 44
                text: qsTr("+ From memory")
                Accessible.name: qsTr("Add something from memory")
                onClicked: page.act("memory")
            }
            PushButton {
                visible: !page.isNarrow
                height: 44
                text: qsTr("Import data")
                onClicked: page.act("import")
            }
            PushButton {
                visible: !page.isNarrow
                width: 44
                height: 44
                leftPadding: 0
                text: "?"
                Accessible.name: qsTr("About this screen")
                onClicked: page.act("help")
            }
            PushButton {
                visible: page.isNarrow && !page.showsOne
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
                    options: [{key: "memory", text: qsTr("Add something from memory")}, {key: "import", text: qsTr("Import data")},
                              {key: "help", text: qsTr("About this screen")}]
                    onChosen: key => page.act(key)
                }
            }
        }
    }

    Flickable {
        id: list
        visible: !page.showsOne
        x: page.edge
        anchors { top: header.bottom; topMargin: 12; bottom: parent.bottom }
        width: page.isNarrow ? page.wide : Math.min(500, page.wide * 0.43)
        contentHeight: rows.height + page.bottomEdge + 16
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        Connections {
            target: App.dataList
            function onFoundChanged() { list.contentY = 0 } // what was found starts at the top
        }
        Column {
            id: rows
            width: list.width
            Column {
                width: parent.width
                spacing: 10
                bottomPadding: 6
                Repeater {
                    model: App.log.sources
                    ManageSource {
                        width: list.width
                        onLeaving: go => page.leave(go)
                    }
                }
                Search {
                    visible: App.dataList.total > 8
                    width: parent.width
                    placeholderText: qsTr("Find one of %1").arg(App.dataList.total)
                    text: App.dataList.search
                    onTextEdited: App.dataList.search = text
                }
                Words {
                    visible: App.dataList.search !== "" && App.dataList.found === 0
                    quiet: true
                    text: qsTr("Nothing here has that in its name.")
                }
            }
            Repeater {
                model: App.dataList
                ManageRow {
                    required property var model
                    width: list.width
                    text: model.name
                    about: model.about
                    count: model.count
                    level: model.level
                    group: model.group
                    fold: model.fold
                    isMore: model.isMore
                    isPicked: !page.isNarrow && model.key !== "" && model.key === App.dataList.picked
                    onClicked: {
                        const key = model.key
                        if (model.group !== "")
                            App.dataList.toggle(model.group)
                        else if (model.isMemory)
                            page.leave(() => App.memory.show(key, "data"))
                        else
                            page.leave(() => App.dataList.picked = key)
                    }
                }
            }
        }
    }

    Rectangle {
        visible: !page.isNarrow || page.showsOne
        anchors { top: header.bottom; topMargin: 12; bottom: parent.bottom; bottomMargin: page.isNarrow ? 0 : page.bottomEdge + 20 }
        x: page.isNarrow ? 0 : list.x + list.width + 28
        width: page.isNarrow ? page.width : page.edge + page.wide - x
        radius: page.isNarrow ? 0 : 20
        color: page.isNarrow ? "transparent" : Theme.soft
        Flickable {
            id: one
            anchors { fill: parent; margins: page.isNarrow ? 0 : 1 }
            contentHeight: details.height + 40 + (page.isNarrow ? page.bottomEdge : 0)
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollBar {}
            ManageDetails {
                id: details
                x: page.isNarrow ? 16 : 24
                y: page.isNarrow ? 4 : 18
                width: parent.width - 2 * x
                onLeaving: go => page.leave(go)
                onKeyChanged: one.contentY = 0
            }
        }
    }

    Sheet {
        id: help
        Words {
            text: qsTr("Manage data")
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Words { text: App.tidy.text }
        Words { text: qsTr("A change is saved right away.") }
        Words {
            text: qsTr("What is from memory is something you remember but didn't record. It is background only, in "
                     + "every project that shows it.")
        }
        PushButton {
            look: "main"
            width: parent.width
            text: qsTr("Done")
            onClicked: help.close()
        }
    }
}
