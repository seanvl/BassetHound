// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// After an import: what should go on the chart?
Item {
    id: screen

    property real bottomEdge: 0

    function finish() {
        App.finishChoosing()
    }

    Page {
        id: page
        anchors { fill: parent; bottomMargin: bar.height }

        TopBar { stage: 2 }
        Title {
            text: qsTr("What should go with %1?").arg(App.measureName)
            topPadding: 12
        }
        Words {
            quiet: true
            font.pixelSize: 18
            text: App.layerList.newText + " " + qsTr("Pick up to %1 to see on the chart. The rest is kept, and you can "
                + "change this at any time.").arg(App.layerList.limit)
        }
        Field {
            width: parent.width
            label: qsTr("Find")
            placeholder: qsTr("Part of a name")
            text: App.layerList.search
            onEdited: text => App.layerList.search = text
        }
        LayerRows {
            width: parent.width
            ticks: true
            onWanted: row => {
                if (row.on || !row.lookedUp)
                    App.layerList.tick(row.key)
                else
                    needs.ask(row)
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
        Flow {
            id: choice
            x: (parent.width - width) / 2
            y: 12
            width: Math.min(page.widest, parent.width - 2 * page.margin)
            spacing: 14
            PushButton {
                look: "main"
                text: App.layerList.onCount > 0 ? qsTr("Show my chart") : qsTr("Show %1 by itself").arg(App.measureName)
                onClicked: screen.finish()
            }
            Words {
                quiet: App.layerList.message === ""
                width: Math.min(implicitWidth, choice.width)
                height: Math.max(54, implicitHeight)
                verticalAlignment: Text.AlignVCenter
                font.pixelSize: 15
                text: App.layerList.message !== "" ? App.layerList.message
                    : qsTr("%1 of %2 picked").arg(App.layerList.onCount).arg(App.layerList.limit)
            }
        }
    }

    LayerDialog {
        id: needs
        onReady: key => App.layerList.tick(key)
    }
}
