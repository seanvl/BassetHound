// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Page {
    id: page

    readonly property bool isNarrow: width < 700
    readonly property bool hasQuestions: dates.visible || repeats.visible || goals.visible
    // The questions beside what the app made of each column.
    readonly property bool isWide: width >= 1000 && hasQuestions
    readonly property var choices: App.tidy.goals
    // With many, the first few and the one that is chosen.
    readonly property bool isLong: choices.length > 7
    readonly property var inSight: isLong ? choices.filter((goal, index) => index < 4 || goal.key === App.tidy.goal) : choices

    widest: 1340
    covered: bar.visible ? 74 : 0

    BottomBar {
        id: bar
        page: page
        visible: !App.tidy.nothingNew
        action: qsTr("Looks right, import it")
        onAgreed: {
            if (!App.finishTidy())
                page.contentY = 0 // what is wrong is said at the top
        }
        onCancelled: App.cancelTidy()
    }

    PageTop {
        title: App.tidy.nothingNew ? qsTr("You already have this data")
            : App.tidy.fromHealth ? qsTr("Your Apple Health data")
            : qsTr("Did the app guess right?")
        isNarrow: page.isNarrow
        back: App.wizard.step !== "" ? qsTr("Questions") : App.projectName
        backName: App.wizard.step !== "" ? qsTr("Back to the questions")
                                         : qsTr("Back to projects. This project is %1.").arg(App.projectName)
        note: App.tidy.nothingNew ? "" : page.isNarrow ? qsTr("2 of 3") : qsTr("Step 2 of 3")
        onBackClicked: App.wizard.step !== "" ? App.showQuestions() : App.showProjects()
    }
    ErrorText { text: App.tidy.error }
    Words {
        quiet: true
        text: App.tidy.text
    }
    Words {
        visible: App.tidy.mainChoices.length === 0
        text: qsTr("The chart needs something measured, such as mood or any set of numbers. You can save "
                 + "this now and bring one in later.")
    }
    PushButton {
        look: "main"
        visible: App.tidy.nothingNew
        text: qsTr("Back to the chart")
        onClicked: App.finishTidy()
    }

    Flow {
        id: parts
        width: parent.width
        spacing: page.isWide ? 24 : 14

        Column {
            visible: page.hasQuestions
            width: page.isWide ? (parts.width - parts.spacing) / 2 : parts.width
            spacing: 14
            DateCard {
                id: dates
                visible: !App.tidy.fromHealth
            }
            Card {
                id: repeats
                visible: App.tidy.repeats !== ""
                Words {
                    text: qsTr("One or two?")
                    font { pixelSize: 18; weight: Font.Bold }
                }
                Words { text: App.tidy.repeats }
                Flow {
                    width: parent.width
                    spacing: 8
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
                visible: page.choices.length > 0 && !App.tidy.nothingNew
                Words {
                    text: qsTr("What would you like to find out?")
                    font { pixelSize: 18; weight: Font.Bold }
                }
                Words {
                    quiet: true
                    text: App.tidy.goalText
                }
                Flow {
                    width: parent.width
                    spacing: 8
                    Repeater {
                        model: page.inSight
                        PushButton {
                            required property var modelData
                            width: Math.min(implicitWidth, parent.width)
                            text: modelData.text
                            chosen: App.tidy.goal === modelData.key
                            onClicked: App.tidy.goal = modelData.key
                        }
                    }
                    PushButton {
                        visible: page.isLong
                        text: qsTr("Choose from all %1").arg(page.choices.length)
                        onClicked: all.open()
                    }
                }
            }
        }
        Column {
            width: page.isWide ? (parts.width - parts.spacing) / 2 : parts.width
            Repeater {
                id: columns
                model: App.tidy.columns
                ColumnCard { opensFirst: columns.count <= 3 }
            }
        }
    }
    ChoiceSheet {
        id: all
        heading: qsTr("What would you like to find out?")
        options: page.choices.map(goal => goal.text)
        onChosen: text => App.tidy.goal = page.choices.find(goal => goal.text === text).key
    }
}
