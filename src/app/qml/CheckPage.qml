// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What is new in Apple Health, before it is added.
Page {
    id: page

    PushButton {
        look: "link"
        text: "\u2039 " + qsTr("Import data")
        onClicked: App.showImport()
    }
    Title {
        text: App.check.nothingNew ? qsTr("Nothing new") : qsTr("New in Apple Health")
        topPadding: 12
    }
    Words { text: App.check.text }
    Words {
        visible: App.check.questions.length > 0
        quiet: true
        text: (App.check.questions.length === 1 ? qsTr("One thing needs your answer.")
                                                : qsTr("%1 things need your answer.").arg(App.check.questions.length))
            + " " + qsTr("What gives way is kept in the project's file.")
    }
    Repeater {
        model: App.check.questions
        Card {
            id: question
            required property var modelData
            required property int index
            Words {
                text: question.modelData.title
                font { pixelSize: 19; weight: Font.ExtraBold }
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
    Words {
        visible: text !== ""
        quiet: true
        text: App.check.others
    }
    PushButton {
        look: "main"
        text: App.check.nothingNew ? qsTr("Back to the chart")
            : App.check.unanswered > 0 ? qsTr("Add the rest, decide later") : qsTr("Save")
        onClicked: App.check.nothingNew ? App.showChart() : App.finishCheck()
    }
}
