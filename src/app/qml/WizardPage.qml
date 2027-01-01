// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// One question about what is being imported, or about an answer that was given before.
Item {
    id: screen

    property real bottomEdge: 0
    readonly property var wizard: App.wizard
    readonly property bool nothingNew: App.tidy.nothingNew && !wizard.changing

    Page {
        id: page
        anchors { fill: parent; bottomMargin: bar.height }

        TopBar {
            visible: !screen.wizard.changing
            stage: 1
        }
        Words {
            visible: screen.wizard.count > 1
            quiet: true
            topPadding: 12
            font { pixelSize: 15; weight: Font.DemiBold }
            text: qsTr("Question %1 of %2").arg(screen.wizard.number).arg(screen.wizard.count)
        }
        Title {
            text: screen.nothingNew ? qsTr("You already have this data") : screen.wizard.title
            topPadding: screen.wizard.count > 1 ? 0 : 12
        }
        Words {
            visible: text !== ""
            quiet: true
            font.pixelSize: 18
            text: screen.nothingNew ? App.tidy.text : screen.wizard.text
        }
        DateCard { visible: screen.wizard.step === "date" }
        Field {
            visible: screen.wizard.isLong
            width: parent.width
            label: qsTr("Find")
            placeholder: qsTr("Part of a name")
            text: screen.wizard.search
            onEdited: text => screen.wizard.search = text
        }
        // Counts and not lists, so that a choice doesn't rebuild them and lose the focus.
        Column {
            id: answers
            readonly property var options: screen.wizard.options
            width: parent.width
            spacing: 10
            Repeater {
                model: answers.options.length
                Column {
                    id: answer
                    required property int index
                    readonly property var option: answers.options[index] ?? ({})
                    readonly property bool isHeading: option.heading !== undefined
                    width: answers.width
                    WizardOption {
                        visible: !answer.isHeading
                        text: answer.option.text ?? ""
                        hint: answer.option.hint ?? ""
                        chosen: answer.option.chosen ?? false
                        isUsual: answer.option.isUsual ?? false
                        onClicked: screen.wizard.choose(answer.option.key)
                    }
                    PushButton {
                        visible: answer.isHeading
                        width: parent.width
                        text: (answer.option.isOpen ? "\u25be " : "\u25b8 ") + (answer.option.heading ?? "")
                        hint: answer.option.hint ?? ""
                        Accessible.name: (answer.option.isOpen ? qsTr("Close %1") : qsTr("Open %1")).arg(answer.option.heading ?? "")
                        onClicked: screen.wizard.toggleGroup(answer.option.heading)
                    }
                }
            }
        }
        Words {
            visible: screen.wizard.isLong && answers.options.length === 0
            quiet: true
            text: qsTr("No column has that in its name.")
        }
        // Made anew each time, so the names are those of the groups it starts with.
        Loader {
            width: parent.width
            active: screen.wizard.grouping
            visible: active
            source: "GroupsEditor.qml"
        }
        ErrorText { text: screen.wizard.changing ? "" : App.tidy.error }
        PushButton {
            visible: !screen.wizard.changing && !screen.nothingNew
            look: "link"
            text: qsTr("Check every detail instead")
            onClicked: App.showDetails()
        }
    }
    // Always in sight, however long the question is.
    Rectangle {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: buttons.height + 24 + screen.bottomEdge
        color: Theme.back
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Flow {
            id: buttons
            x: (parent.width - width) / 2
            y: 12
            width: Math.min(page.widest, parent.width - 2 * page.margin)
            spacing: 12
            PushButton {
                look: "main"
                enabled: screen.wizard.ready
                text: screen.nothingNew ? qsTr("Back to the chart") : screen.wizard.changing ? qsTr("Use this")
                    : screen.wizard.number < screen.wizard.count || screen.wizard.step === "date" ? qsTr("Next") : qsTr("Done")
                onClicked: App.nextQuestion()
            }
            PushButton {
                visible: !screen.nothingNew
                height: 54
                text: screen.wizard.changing || screen.wizard.number === 1 ? qsTr("Cancel") : qsTr("Back")
                onClicked: App.previousQuestion()
            }
            PushButton {
                visible: !screen.wizard.changing && screen.wizard.count > 1 && screen.wizard.number < screen.wizard.count
                         && screen.wizard.ready
                look: "link"
                height: 54
                text: qsTr("Skip the questions")
                onClicked: App.skipQuestions()
            }
        }
    }
    // A new question starts at its top.
    Connections {
        target: screen.wizard
        property string shown: screen.wizard.step
        function onChanged() {
            if (shown !== screen.wizard.step) {
                shown = screen.wizard.step
                page.contentY = 0
            }
        }
    }
}
