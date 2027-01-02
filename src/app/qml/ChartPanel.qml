// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// What is on the chart and what can go on it: beside the chart, or over the lower part of it where
// the screen is taller than wide, so that each change is seen at once.
Popup {
    id: panel

    property bool isBelow: false // over the lower part
    property bool isBeside: false // the chart made room for it
    property real bottomEdge: 0
    // The user wants this on or off: key, on, lookedUp and weather.
    signal wanted(var row)

    readonly property real space: isBelow && width > 700 ? 24 : 16

    padding: 0
    focus: true
    closePolicy: isBeside ? Popup.CloseOnEscape : Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onClosed: App.chartList.search = ""

    background: Item {
        clip: true
        Rectangle {
            width: parent.width
            height: parent.height + radius // its lower corners are out of sight
            radius: panel.isBelow ? 20 : 0
            color: Theme.soft
            border { width: panel.isBelow || panel.isBeside ? 0 : 1; color: Theme.line }
        }
    }
    contentItem: Item {
        Column {
            id: top // no focus on its own, which would bring up a phone's keyboard
            x: panel.space
            y: 12
            width: parent.width - 2 * x
            spacing: 10
            Item {
                width: parent.width
                height: 44
                Words {
                    anchors { left: parent.left; right: done.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                    text: App.layerListName
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font { pixelSize: 20; weight: Font.ExtraBold }
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                PushButton {
                    id: done
                    anchors.right: parent.right
                    look: "main"
                    height: 44
                    font.pixelSize: 16
                    text: qsTr("Done")
                    onClicked: panel.close()
                }
            }
            Search {
                visible: App.chartList.total > 8
                width: parent.width
                placeholderText: qsTr("Find one of %1").arg(App.chartList.total)
                text: App.chartList.search
                onTextEdited: App.chartList.search = text
            }
            Words {
                visible: text !== ""
                text: App.layerList.message
                font { pixelSize: 15; weight: Font.DemiBold }
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
        Flickable {
            id: list
            anchors { left: parent.left; right: parent.right; top: top.bottom; topMargin: 4; bottom: dots.top }
            contentHeight: rows.height + 12
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            Connections {
                target: App.chartList
                function onSearchChanged() { list.contentY = 0 } // what was found starts at the top
            }
            Column {
                id: rows
                x: panel.space
                width: parent.width - 2 * x
                Repeater {
                    model: App.chartList
                    ManageRow {
                        required property var model
                        width: rows.width
                        switches: true
                        text: model.name
                        count: model.count
                        level: model.level
                        group: model.group
                        fold: model.fold
                        isMore: model.isMore
                        isTicked: model.isTicked
                        onClicked: {
                            if (model.group !== "")
                                App.chartList.toggle(model.group)
                            else
                                panel.wanted(App.chartList.facts(model.key))
                        }
                    }
                }
                Words {
                    visible: App.chartList.search !== "" && App.chartList.found === 0
                    quiet: true
                    topPadding: 8
                    text: qsTr("Nothing here has that in its name.")
                }
            }
        }
        // How the chart is drawn, so it stays in view below what is on it.
        SwitchRow {
            id: dots
            anchors { bottom: parent.bottom; bottomMargin: (Keyboard.covers > 0 ? 0 : panel.bottomEdge) + 4 }
            x: panel.space
            width: parent.width - 2 * x
            text: qsTr("Dots for exact values")
            on: App.showDots
            onClicked: App.showDots = !App.showDots
        }
    }
}
