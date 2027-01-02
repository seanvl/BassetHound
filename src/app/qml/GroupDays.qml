// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The days of the group that was tapped, a few at first.
Column {
    id: days

    readonly property int few: 4
    readonly property var all: App.yesNo.pickedDays
    property bool showsAll: false

    Connections {
        target: App.yesNo
        function onPicked() { days.showsAll = false }
    }

    Repeater {
        model: days.showsAll ? days.all : days.all.slice(0, days.few)
        Column {
            id: day
            required property var modelData
            width: days.width
            topPadding: 7
            bottomPadding: 7
            Words {
                text: day.modelData.date + (day.modelData.against ? " \u00b7 " + qsTr("unlike the rest") : "")
                font { pixelSize: 15; weight: Font.DemiBold }
            }
            Words { quiet: true; text: day.modelData.values; font.pixelSize: 14 }
        }
    }
    Words {
        visible: days.showsAll && text !== ""
        quiet: true
        text: App.yesNo.pickedDaysNote
        font.pixelSize: 14
    }
    PushButton {
        visible: days.all.length > days.few
        look: "link"
        text: days.showsAll ? qsTr("Show fewer days") : qsTr("Show more days")
        onClicked: days.showsAll = !days.showsAll
    }
}
