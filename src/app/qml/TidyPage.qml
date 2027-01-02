// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Page {
    id: page

    TopBar { stage: 1 }
    PushButton {
        visible: App.wizard.step !== ""
        look: "link"
        text: "\u2039 " + qsTr("Back to the questions")
        onClicked: App.showQuestions()
    }
    Title {
        text: App.tidy.nothingNew ? qsTr("You already have this data")
            : App.tidy.fromHealth ? qsTr("Your Apple Health data")
            : qsTr("Did the app guess right?")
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

    DateCard { visible: !App.tidy.fromHealth }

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
    Repeater {
        model: App.tidy.columns
        ColumnCard {}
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
            text: qsTr("Looks right, import it")
            onClicked: App.finishTidy()
        }
        PushButton {
            text: qsTr("Cancel")
            height: 54
            onClicked: App.cancelTidy()
        }
    }
}
