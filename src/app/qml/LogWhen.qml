// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// When an entry was. The time follows the clock until someone changes it.
Rectangle {
    id: panel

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
                    panel.showWhen()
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

    function showWhen() {
        date.text = App.log.date
        time.text = App.log.time
    }
    Component.onCompleted: showWhen()
    Timer {
        interval: 5000
        repeat: true
        running: App.log.isNow && App.log.dateError === "" && App.log.timeError === ""
        onTriggered: panel.showWhen()
    }
}
