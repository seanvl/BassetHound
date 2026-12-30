// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Asks which city to work out daylight for.
Sheet {
    id: dialog

    property var found: []

    onOpened: {
        city.text = ""
        found = []
        city.input.forceActiveFocus()
    }

    Words {
        text: qsTr("Which city are you in?")
        font { pixelSize: 24; weight: Font.ExtraBold }
    }
    Words {
        quiet: true
        text: qsTr("The app works out the hours of daylight for each day from it. The city stays on this "
                 + "device. A larger city nearby is close enough.")
    }
    Field {
        id: city
        width: parent.width
        label: qsTr("City")
        placeholder: qsTr("Such as Oslo or Portland, Maine")
        error: text.trim() !== "" && dialog.found.length === 0
            ? qsTr("No city by that name. Check the spelling, or try a larger city nearby.") : ""
        onEdited: text => dialog.found = App.findCities(text)
        onAccepted: {
            if (dialog.found.length > 0)
                dialog.choose(0)
        }
    }
    function choose(index) {
        App.chooseCity(index)
        close()
    }
    Repeater {
        model: dialog.found
        PushButton {
            required property int index
            required property var modelData
            width: parent.width
            text: modelData.name
            Accessible.name: modelData.name + ", " + modelData.where
            hint: modelData.where
            onClicked: dialog.choose(index)
        }
    }
    PushButton {
        look: "link"
        text: qsTr("Cancel")
        onClicked: dialog.close()
    }
    Words {
        quiet: true
        font.pixelSize: 13
        text: qsTr("Cities from GeoNames.org, CC BY 4.0")
    }
}
