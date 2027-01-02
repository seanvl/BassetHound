// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// What to bring in from Apple Health, and what came in from there already.
Card {
    id: card

    readonly property var known: App.log.sources.find(source => source.isHealth)
    property bool choosing: !known // what to bring in
    // Columns as wide as the longest name needs.
    readonly property int columns: width >= 600 ? 3 : 2

    Words {
        text: qsTr("Apple Health")
        font { pixelSize: 20; weight: Font.Bold }
    }
    Words {
        visible: Boolean(card.known)
        quiet: true
        text: !card.known ? "" : qsTr("This project has %1. The newest is from %2.")
            .arg(card.known.count).arg(card.known.newest)
    }
    PushButton {
        look: "main"
        width: Math.min(parent.width, 320)
        visible: Boolean(card.known)
        enabled: !App.healthLoading
        text: App.healthLoading ? qsTr("Reading") : qsTr("Check for new data")
        onClicked: App.checkHealth()
    }
    HealthSaving {
        visible: card.known?.savable ?? false
        width: parent.width
    }
    PushButton {
        visible: !card.choosing
        text: qsTr("Choose what to bring in")
        onClicked: card.choosing = true
    }
    Words {
        visible: card.choosing
        quiet: true
        text: qsTr("Your device asks first. Reading changes nothing there.")
    }
    Grid {
        id: kinds
        visible: card.choosing
        width: parent.width
        columns: card.columns
        component Kind: Item {
            property alias text: tick.text
            property alias checked: tick.checked
            width: kinds.width / kinds.columns
            height: tick.height
            Tick { id: tick }
        }
        Kind { id: mood; text: qsTr("Mood"); checked: true }
        Kind { id: sleep; text: qsTr("Sleep"); checked: true }
        Kind { id: steps; text: qsTr("Steps"); checked: true }
        Kind { id: medications; text: qsTr("Medications") }
    }
    Words {
        visible: card.choosing && medications.checked
        quiet: true
        font.pixelSize: 15
        text: qsTr("Doses you marked as taken or skipped. This needs iOS or iPadOS 26. The first time, your "
                 + "device asks which medications the app may read. Later you can change that in the Health app.")
    }
    PushButton {
        look: card.known ? "plain" : "main"
        width: card.columns === 2 ? parent.width : Math.min(parent.width, 320)
        visible: card.choosing
        enabled: !App.healthLoading && (mood.checked || sleep.checked || steps.checked || medications.checked)
        text: App.healthLoading ? qsTr("Reading") : qsTr("Read from Apple Health")
        onClicked: App.importHealth(mood.checked, sleep.checked, steps.checked, medications.checked)
    }
}
