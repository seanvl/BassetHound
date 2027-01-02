// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// After an import: what should go on the chart?
Item {
    id: screen

    property real bottomEdge: 0
    readonly property bool isNarrow: width < 700
    readonly property bool isWide: width >= 1000

    function finish() {
        App.finishChoosing()
    }

    Page {
        id: page
        anchors { fill: parent; bottomMargin: bar.height }

        widest: 1340

        PageTop {
            title: qsTr("What should go with %1?").arg(App.measureName)
            isNarrow: screen.isNarrow
            back: App.projectName
            backName: qsTr("Back to projects. This project is %1.").arg(App.projectName)
            note: screen.isNarrow ? qsTr("3 of 3") : qsTr("Step 3 of 3")
            onBackClicked: App.showProjects()
        }
        Flow {
            id: parts
            width: parent.width
            spacing: screen.isWide ? 24 : 14
            Column {
                width: screen.isWide ? 380 : parts.width
                spacing: 14
                Words {
                    quiet: true
                    text: App.layerList.newText + " " + qsTr("Pick up to %1 to see on the chart. The rest is kept, and you can "
                        + "change this at any time.").arg(App.layerList.limit)
                }
                Search {
                    width: parent.width
                    placeholderText: qsTr("Find by name")
                    text: App.layerList.search
                    onTextEdited: App.layerList.search = text
                }
            }
            LayerRows {
                width: screen.isWide ? parts.width - 380 - parts.spacing : parts.width
                onWanted: row => {
                    if (row.on || !row.lookedUp)
                        App.layerList.tick(row.key)
                    else
                        needs.ask(row)
                }
            }
        }
    }
    // Always in sight, however long the list is.
    Rectangle {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: choice.height + 24 + screen.bottomEdge
        color: Theme.back
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Item {
            id: choice
            x: (parent.width - width) / 2
            y: 12
            width: Math.min(page.widest, parent.width - 2 * page.margin)
            height: Math.max(50, said.implicitHeight)
            Words {
                id: said
                anchors { left: parent.left; right: show.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                quiet: App.layerList.message === ""
                font.pixelSize: 15
                text: App.layerList.message !== "" ? App.layerList.message
                    : qsTr("%1 of %2 picked").arg(App.layerList.onCount).arg(App.layerList.limit)
                Accessible.role: Accessible.AlertMessage
            }
            PushButton {
                id: show
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                look: "main"
                height: 50
                width: Math.min(implicitWidth, parent.width * 0.65)
                text: App.layerList.onCount > 0 ? qsTr("Show my chart") : qsTr("Show %1 by itself").arg(App.measureName)
                onClicked: screen.finish()
            }
        }
    }

    LayerDialog {
        id: needs
        onReady: key => App.layerList.tick(key)
    }
}
