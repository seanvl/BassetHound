// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// An entry for something that is already there.
Column {
    id: card

    required property var thing
    property bool choosing: false // how it is logged
    property bool elsewhere: false // whether the user wants to log it where the data comes from
    property bool agreed: !thing.warns // to adding it here
    property string pending: "" // what was tapped before the question came
    signal given(string value)
    readonly property bool fromHealth: thing.source === "Apple Health"

    spacing: 14

    // The answer is known already, so it is not asked for again.
    onAgreedChanged: {
        const value = pending
        pending = ""
        if (agreed && value !== "")
            given(value)
    }

    Rectangle {
        visible: !card.agreed && !card.elsewhere
        width: parent.width
        height: warning.height + 36
        radius: 20
        color: "transparent"
        border { width: 2; color: Theme.up }
        Column {
            id: warning
            x: 18
            y: 18
            width: parent.width - 36
            spacing: 10
            Words {
                text: qsTr("%1 comes from %2").arg(card.thing.name).arg(card.thing.source)
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                text: card.thing.savable
                    ? qsTr("The app can save the moods you log here in Apple Health too, so your other apps have them. "
                         + "Without that, they stay in this app.")
                    : card.fromHealth
                    ? qsTr("An entry you add here stays in this app. Apple Health and your other apps won't have it.")
                    : qsTr("An entry you add here stays in this app. The file won't have it.")
            }
            Words {
                quiet: card.thing.savable
                text: card.thing.savable
                    ? qsTr("Your device asks whether you allow it. The seven levels are saved evenly from -1, Very "
                         + "Unpleasant, to 1, Very Pleasant.")
                    : card.fromHealth ? qsTr("If you log it in Apple Health instead, this app can read it from there.")
                                      : qsTr("If you add it to the file instead, you can import the file again.")
            }
            Words {
                visible: card.thing.savable
                quiet: true
                text: qsTr("Health may sync them through iCloud, and apps you allow in Health can read them.")
            }
            Tick {
                id: never
                text: qsTr("Do not remind me again")
            }
            ErrorText { text: card.thing.savable ? App.healthSaver.problem : "" }
            Flow {
                width: parent.width
                spacing: 10
                PushButton {
                    visible: card.thing.savable
                    look: "main"
                    width: Math.min(implicitWidth, parent.width)
                    enabled: !App.healthSaver.asking
                    text: qsTr("Save them there too")
                    onClicked: App.healthSaver.setOn(true)
                }
                PushButton {
                    visible: !card.thing.savable
                    look: "main"
                    width: Math.min(implicitWidth, parent.width)
                    text: card.fromHealth ? qsTr("Log it in Apple Health") : qsTr("Add it to the file")
                    onClicked: {
                        card.elsewhere = true
                        if (never.checked)
                            App.log.setReminds(card.thing.source, false)
                    }
                }
                PushButton {
                    height: 54
                    width: Math.min(implicitWidth, parent.width)
                    text: card.thing.savable ? qsTr("Only in this app") : qsTr("Add it here anyway")
                    onClicked: {
                        card.agreed = true
                        if (never.checked)
                            App.log.setReminds(card.thing.source, false)
                    }
                }
            }
        }
    }
    Card {
        visible: card.elsewhere
        Words {
            text: card.fromHealth ? qsTr("Log it in the Health app, as you usually do. Then come back here and check for new "
                                       + "data. Your entry is added, with nothing else to set up.")
                                  : qsTr("Add it to %1. Then choose Import data and pick the file again. Only what is new is "
                                       + "added.").arg(card.thing.source)
        }
        PushButton {
            readonly property bool checks: card.fromHealth && App.hasHealth
            enabled: !App.healthLoading
            text: !checks ? qsTr("Import data") : App.healthLoading ? qsTr("Reading") : qsTr("Check for new data")
            onClicked: checks ? App.checkHealth() : App.showImport()
        }
    }

    Words {
        visible: input.visible && card.thing.source !== ""
        quiet: true
        text: card.thing.saves ? qsTr("Moods you log here are saved in Apple Health too.")
            : card.fromHealth ? qsTr("Stays in this app. Apple Health won't have it.")
                              : qsTr("Stays in this app. The file won't have it.")
    }
    ErrorText { text: input.visible && card.thing.saves ? App.healthSaver.problem : "" }
    Column {
        id: input
        width: parent.width
        spacing: 14
        visible: card.agreed && !card.elsewhere
        EntryInput {
            width: parent.width
            name: card.thing.name
            way: card.thing.way
            yes: card.thing.yes
            no: card.thing.no
            options: card.thing.options
            unit: card.thing.unit
            error: card.thing.error
            usual: card.thing.usual
            onGiven: value => card.given(value)
        }
        Words {
            visible: text !== ""
            quiet: true
            font.pixelSize: 14
            text: card.thing.last
        }
        Flow {
            visible: card.thing.ways.length > 0
            width: parent.width
            spacing: 18
            PushButton {
                look: "link"
                text: card.thing.way === "yesno" ? qsTr("Add more detail") : qsTr("Change the detail")
                Accessible.name: text + ", " + card.thing.name
                onClicked: card.choosing = !card.choosing
            }
        }
        Column {
            visible: card.choosing && card.thing.ways.length > 0
            width: parent.width
            spacing: 10
            Flow {
                width: parent.width
                spacing: 8
                Repeater {
                    model: card.thing.ways
                    PushButton {
                        required property var modelData
                        text: modelData.name
                        chosen: modelData.chosen
                        onClicked: App.log.setWay(card.thing.key, modelData.way)
                    }
                }
            }
            Words {
                quiet: true
                font.pixelSize: 14
                text: qsTr("What you logged before stays as it was, and you can switch back at any time.")
            }
        }
    }
}
