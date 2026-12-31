// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Asks what to lay under the measure. The first time it also asks for the city,
// and whether the app may look up weather.
Sheet {
    id: dialog

    property string step: "layer" // "layer", "city" or "weather"
    property var wanted: null // the one that was picked, or null when only the city changes
    property var found: []
    signal added(string key)

    readonly property var free: App.layers.filter(layer => !layer.shown)

    function askLayer() {
        wanted = null
        step = "layer"
        open()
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
    // Asks for whatever is still missing, and then adds the layer.
    function carryOn() {
        if (wanted !== null && App.cityName === "")
            return showCity()
        if (wanted !== null && wanted.weather && !App.weatherAllowed) {
            step = "weather"
            return
        }
        if (wanted !== null) {
            const key = wanted.key
            App.addLayer(key)
            added(key)
        }
        close()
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
        text: dialog.step === "layer" ? qsTr("What would you like to add?")
            : dialog.step === "city" ? qsTr("Which city are you in?") : qsTr("Look up the weather?")
        font { pixelSize: 24; weight: Font.ExtraBold }
    }

    Words {
        visible: dialog.step === "layer"
        quiet: true
        text: dialog.free.length > 0 ? qsTr("It goes under %1, on the same dates.").arg(App.measureName)
                                     : qsTr("Everything is on the chart already.")
    }
    Repeater {
        model: dialog.step === "layer" ? dialog.free : []
        PushButton {
            required property var modelData
            width: parent.width
            text: modelData.name
            hint: modelData.hint
            Accessible.name: modelData.name + ". " + modelData.hint
            onClicked: {
                dialog.wanted = modelData
                dialog.carryOn()
            }
        }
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
        text: qsTr("Your records stay on this device. Like any website, NASA can see your internet "
                 + "address. The app asks again when there are new days to fill in, or when you change "
                 + "the city. It stops when you remove the weather from the chart.")
    }
    PushButton {
        visible: dialog.step === "weather"
        look: "main"
        text: qsTr("Look it up")
        onClicked: {
            App.allowWeather()
            dialog.carryOn()
        }
    }

    PushButton {
        look: "link"
        text: qsTr("Cancel")
        onClicked: dialog.close()
    }
    Words {
        visible: dialog.step === "city"
        quiet: true
        font.pixelSize: 13
        text: qsTr("Cities from GeoNames.org, CC BY 4.0")
    }
}
