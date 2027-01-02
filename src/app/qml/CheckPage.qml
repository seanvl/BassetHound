// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What is new in Apple Health, before it is added.
Page {
    id: page

    readonly property bool isNarrow: width < 700

    widest: 1340
    covered: bar.visible ? 74 : 0

    BottomBar {
        id: bar
        page: page
        visible: !App.check.nothingNew
        action: App.check.unanswered > 0 ? (isNarrow ? qsTr("Add the rest") : qsTr("Add the rest, decide later")) : qsTr("Save")
        onAgreed: App.finishCheck()
        onCancelled: App.showImport()
    }

    PageTop {
        title: App.check.nothingNew ? qsTr("Nothing new") : qsTr("New in Apple Health")
        isNarrow: page.isNarrow
        back: qsTr("Import data")
        onBackClicked: App.showImport()
    }
    Words { text: App.check.text }
    Words {
        visible: App.check.questions.length > 0
        quiet: true
        text: (App.check.questions.length === 1 ? qsTr("One thing needs your answer.")
                                                : qsTr("%1 things need your answer.").arg(App.check.questions.length))
            + " " + qsTr("What gives way is kept in the project's file.")
    }
    Flow {
        id: questions
        width: parent.width
        spacing: 14
        Repeater {
            model: App.check.questions
            Card {
                id: question
                width: page.width >= 1000 && App.check.questions.length > 1 ? (questions.width - 14) / 2 : questions.width
                required property var modelData
                required property int index
                Words {
                    text: question.modelData.title
                    font { pixelSize: 18; weight: Font.Bold }
                }
                Words {
                    quiet: true
                    text: question.modelData.text
                }
                Flow {
                    width: parent.width
                    spacing: 10
                    PushButton {
                        width: Math.min(implicitWidth, parent.width)
                        text: question.modelData.yes
                        chosen: question.modelData.answer === 1
                        onClicked: App.check.answer(question.index, true)
                    }
                    PushButton {
                        width: Math.min(implicitWidth, parent.width)
                        text: question.modelData.no
                        chosen: question.modelData.answer === 0
                        onClicked: App.check.answer(question.index, false)
                    }
                }
            }
        }
    }
    Words {
        visible: text !== ""
        quiet: true
        text: App.check.others
    }
    PushButton {
        visible: App.check.nothingNew
        look: "main"
        text: qsTr("Back to the chart")
        onClicked: App.showChart()
    }
}
