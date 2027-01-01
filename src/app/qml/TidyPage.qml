// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Page {
    id: page

    TopBar {
        visible: App.tidy.importing
        stage: 1
    }
    PushButton {
        visible: !App.tidy.importing
        look: "link"
        text: "\u2039 " + (App.hasData ? qsTr("Chart") : qsTr("Back"))
        onClicked: App.cancelTidy()
    }
    PushButton {
        visible: App.tidy.importing && App.wizard.step !== ""
        look: "link"
        text: "\u2039 " + qsTr("Back to the questions")
        onClicked: App.showQuestions()
    }
    Title {
        text: App.tidy.nothingNew ? qsTr("You already have this data")
            : App.tidy.fromHealth ? qsTr("Your Apple Health data")
            : App.tidy.importing ? qsTr("Did the app guess right?") : qsTr("Manage data")
        topPadding: 12
    }
    Words {
        quiet: true
        font.pixelSize: 18
        text: App.tidy.text
    }
    PushButton {
        look: "main"
        visible: App.tidy.nothingNew
        text: qsTr("Back to the chart")
        onClicked: App.finishTidy()
    }

    DateCard { visible: App.tidy.importing && !App.tidy.fromHealth }

    Card {
        visible: App.tidy.repeats !== ""
        Words {
            text: qsTr("One or two?")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words { text: App.tidy.repeats }
        Flow {
            width: parent.width
            spacing: 10
            Repeater {
                model: [[1, qsTr("They are separate")], [0, qsTr("The same one twice")]]
                PushButton {
                    required property var modelData
                    width: Math.min(implicitWidth, parent.width)
                    text: modelData[1]
                    chosen: App.tidy.repeatsCount === modelData[0]
                    onClicked: App.tidy.repeatsCount = modelData[0]
                }
            }
        }
    }
    Card {
        id: goals
        visible: App.tidy.goals.length > 0 && !App.tidy.nothingNew
        Words {
            text: qsTr("What would you like to find out?")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: App.tidy.goalText
        }
        Flow {
            width: parent.width
            spacing: 10
            Repeater {
                model: App.tidy.goals
                PushButton {
                    required property var modelData
                    width: Math.min(implicitWidth, parent.width)
                    text: modelData.text
                    chosen: App.tidy.goal === modelData.key
                    onClicked: App.tidy.goal = modelData.key
                }
            }
        }
    }
    Card {
        visible: App.tidy.mainChoices.length > 1 && !App.tidy.importing
        Words {
            text: qsTr("What should the chart open on?")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Flow {
            width: parent.width
            spacing: 10
            Repeater {
                model: App.tidy.mainChoices
                PushButton {
                    required property var modelData
                    text: modelData.name === "" ? qsTr("(no name)") : modelData.name
                    chosen: App.tidy.mainKey === modelData.key
                    onClicked: App.tidy.mainKey = modelData.key
                }
            }
        }
    }

    Repeater {
        model: App.tidy.importing ? [] : App.log.sources
        Card {
            id: source
            required property var modelData
            Words {
                text: source.modelData.name
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                quiet: true
                text: qsTr("%1. The newest is from %2.").arg(source.modelData.holds).arg(source.modelData.newest)
            }
            HealthSaving {
                visible: source.modelData.savable
                width: parent.width
            }
            Tick {
                text: source.modelData.savable ? qsTr("Remind me when an entry I add stays in this app")
                                               : qsTr("Remind me that entries I add stay in this app")
                checked: source.modelData.reminds
                onToggled: App.log.setReminds(source.modelData.name, checked)
            }
            PushButton {
                visible: source.modelData.isHealth && App.hasHealth
                enabled: !App.healthLoading
                text: App.healthLoading ? qsTr("Reading") : qsTr("Check for new data")
                onClicked: App.checkHealth()
            }
            PushButton {
                visible: App.recipes.isFor(source.modelData.name)
                look: "link"
                text: qsTr("How this project reads it: %1").arg(App.recipes.current.name)
                onClicked: App.showRecipes()
            }
        }
    }
    MemoryCard { visible: !App.tidy.importing }
    Repeater {
        model: App.tidy.columns
        ColumnCard {
            onTakeOutAsked: remove.ask(key, name)
            onEntriesAsked: App.showEntries(key)
            onCountAsked: count.openFor(key, name)
        }
    }

    Words {
        visible: App.tidy.mainChoices.length === 0
        text: qsTr("The chart needs something measured, such as mood or any set of numbers. You can save "
                 + "this now and bring one in later.")
    }
    ErrorText { text: App.tidy.error }
    Flow {
        visible: !App.tidy.nothingNew
        width: parent.width
        spacing: 12
        PushButton {
            look: "main"
            text: App.tidy.importing ? qsTr("Looks right, import it") : qsTr("Save")
            onClicked: App.finishTidy()
        }
        PushButton {
            text: qsTr("Cancel")
            height: 54
            onClicked: App.cancelTidy()
        }
    }

    CountDialog { id: count }
    AskDialog {
        id: remove
        property string key
        property string name
        function ask(key, name) {
            remove.key = key
            remove.name = name === "" ? qsTr("(no name)") : name
            open()
        }
        heading: qsTr("Take %1 out of this project?").arg(name)
        body: qsTr("Nothing is deleted. It stays in My data, and you can use it again with Import data. How this "
                 + "project shows it now is forgotten.")
        action: qsTr("Take it out")
        onAgreed: App.takeOut(key)
    }
}
