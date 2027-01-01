// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Everything that can go on the chart, one row each, under the file it came from.
Column {
    id: list

    // Tick boxes with some detail, or switches in a small space.
    property bool ticks: false
    // The user wants this row on or off.
    signal wanted(var row)

    Repeater {
        model: App.layerList
        Column {
            id: entry

            required property int index
            required property string key
            required property string name
            required property string hint
            required property bool isNew
            required property bool on
            required property bool lookedUp
            required property bool weather
            required property var shape
            required property string heading
            required property string count
            required property int inGroup
            required property string group
            required property string fold
            required property bool headingOnly

            width: list.width

            PushButton {
                visible: entry.fold !== ""
                width: parent.width
                height: 48
                leftPadding: 4
                look: "link"
                underlined: false
                ink: Theme.ink
                text: (entry.fold === "open" ? "\u25be  " : "\u25b8  ") + entry.heading
                Accessible.name: (entry.fold === "open" ? qsTr("Close %1, with %2") : qsTr("Open %1, with %2"))
                    .arg(entry.heading).arg(entry.count)
                onClicked: entry.fold === "open" ? App.layerList.close(entry.group) : App.layerList.showAll(entry.group)
                Words {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    width: implicitWidth
                    quiet: true
                    font.pixelSize: 15
                    text: entry.count
                }
            }
            Item {
                visible: entry.heading !== "" && entry.fold === ""
                width: parent.width
                height: visible ? (entry.index === 0 ? 38 : 44) : 0
                Words {
                    anchors { left: parent.left; right: total.left; rightMargin: 10; bottom: parent.bottom; bottomMargin: 6 }
                    text: entry.heading
                    elide: Text.ElideMiddle
                    wrapMode: Text.NoWrap
                    font { pixelSize: 15; weight: Font.Bold }
                }
                Words {
                    id: total
                    anchors { right: parent.right; bottom: parent.bottom; bottomMargin: 6 }
                    width: implicitWidth
                    quiet: true
                    text: entry.count
                    font.pixelSize: 15
                }
            }
            LayerRow {
                visible: !entry.headingOnly
                width: parent.width
                ticks: list.ticks
                name: entry.name
                hint: list.ticks ? entry.hint : ""
                isNew: entry.isNew
                on: entry.on
                shape: list.ticks ? entry.shape : []
                onClicked: list.wanted({key: entry.key, on: entry.on, lookedUp: entry.lookedUp, weather: entry.weather})
            }
            PushButton {
                visible: entry.inGroup > 0
                look: "link"
                text: qsTr("Show all %1").arg(entry.inGroup)
                Accessible.name: qsTr("Show all %1 from %2").arg(entry.inGroup).arg(entry.group)
                onClicked: App.layerList.showAll(entry.group)
            }
        }
    }
    Words {
        visible: App.layerList.found === 0
        quiet: true
        topPadding: 12
        bottomPadding: 12
        text: App.layerList.search.trim() !== ""
            ? qsTr("Nothing by that name in this project. Check the spelling.")
            : qsTr("There is nothing else in this project yet.")
    }
}
