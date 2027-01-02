// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One of many answers, with a search. Those that are used most come first.
Sheet {
    id: sheet

    property string heading
    property var options: []
    property int usual: 0 // how many of them come first
    signal chosen(string value)

    readonly property string wanted: search.text.trim().toLowerCase()
    readonly property var found: wanted === "" ? options : options.filter(one => one.toLowerCase().includes(wanted))

    onOpened: search.clear()

    // Not in the row, because closing takes that away.
    function choose(value) {
        close()
        chosen(value)
    }

    Item {
        width: parent.width
        height: 44
        Words {
            anchors { left: parent.left; right: cancel.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            text: sheet.heading
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            font { pixelSize: 22; weight: Font.ExtraBold }
        }
        PushButton {
            id: cancel
            anchors.right: parent.right
            height: 44
            text: qsTr("Cancel")
            onClicked: sheet.close()
        }
    }
    Search {
        id: search
        width: parent.width
        placeholderText: qsTr("Find one of %1").arg(sheet.options.length)
    }
    Column {
        width: parent.width
        Repeater {
            model: sheet.opened ? sheet.found : []
            Column {
                id: row
                required property int index
                required property string modelData
                readonly property bool starts: sheet.wanted === "" && sheet.usual > 0 && (index === 0 || index === sheet.usual)
                width: parent.width
                ManageRow {
                    visible: row.starts
                    width: parent.width
                    group: "part" // a heading that does not fold
                    text: row.index === 0 ? qsTr("Your usual ones") : qsTr("All the others")
                    count: row.index === 0 ? sheet.usual : sheet.options.length - sheet.usual
                }
                ManageRow {
                    width: parent.width
                    level: sheet.usual > 0 && sheet.wanted === "" ? 1 : 0
                    text: row.modelData
                    onClicked: sheet.choose(row.modelData)
                }
            }
        }
        Words {
            visible: sheet.found.length === 0
            quiet: true
            text: qsTr("Nothing here has that in its name.")
        }
    }
}
