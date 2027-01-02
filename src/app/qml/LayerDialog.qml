// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Daylight and weather need a city, and weather needs the user's agreement to look it
// up. This asks for whatever is missing.
Sheet {
    id: dialog
    title: dialog.step === "city" ? qsTr("Which city are you in?") : qsTr("Look up the weather?")

    property string step: "city" // or "weather"
    property var wanted: null // what the user wants on the chart, or null when only the city changes
    property var found: []
    signal ready(string key) // nothing is missing any more

    // `row` needs key, lookedUp and weather. Other data needs nothing.
    function ask(row) {
        wanted = row
        carryOn()
    }
    function askCity() {
        wanted = null
        showCity()
        open()
    }
    function showCity() {
        city.text = ""
        found = []
        step = "city"
        city.input.forceActiveFocus()
    }
    // Asks for the next thing that is missing, if there is one.
    function carryOn() {
        if (wanted !== null && wanted.lookedUp && App.cityName === "") {
            showCity()
            open()
        } else if (wanted !== null && wanted.weather && !App.weatherAllowed) {
            step = "weather"
            open()
        } else {
            close()
            if (wanted !== null)
                ready(wanted.key)
        }
    }
    function choose(index) {
        App.chooseCity(index)
        carryOn()
    }

    onOpened: {
        if (step === "city")
            city.input.forceActiveFocus()
    }


    Words {
        visible: dialog.step === "city"
        quiet: true
        text: qsTr("The app uses it for daylight and weather. A larger city nearby is close enough.")
    }
    Field {
        id: city
        visible: dialog.step === "city"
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
    Repeater {
        model: dialog.step === "city" ? dialog.found : []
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

    Words {
        visible: dialog.step === "weather"
        text: qsTr("The app gets weather from NASA, the US space agency, over the internet. It sends "
                 + "a rough position for your city (%1) and the first and last date to look up.")
            .arg(App.weatherPlace)
    }
    Words {
        visible: dialog.step === "weather"
        quiet: true
        text: qsTr("It does not send your records. Like any website, NASA can see your internet "
                 + "address. The app asks again when there are new days to fill in, or when you change "
                 + "the city. It stops when you remove the weather from the chart.")
    }

    Words {
        visible: dialog.step === "city"
        quiet: true
        font.pixelSize: 13
        text: qsTr("Cities from GeoNames.org, CC BY 4.0")
    }

    footer: [
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            visible: dialog.step === "weather"
            look: "main"
            height: 46
            font.pixelSize: 16
            text: qsTr("Look it up")
            onClicked: {
                App.allowWeather()
                dialog.carryOn()
            }
        },
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Cancel")
            onClicked: dialog.close()
        }
    ]
}
