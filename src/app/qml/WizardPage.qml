// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// One question at a time about what is being imported. WizardModel knows which ones matter.
Item {
    id: screen

    property real bottomEdge: 0
    readonly property var wizard: App.wizard
    readonly property bool nothingNew: App.tidy.nothingNew && !wizard.changing
    readonly property bool isNarrow: width < 700
    readonly property bool canSkip: !wizard.changing && wizard.count > 1 && wizard.number < wizard.count && wizard.ready
    // The list, or the groups of mood, beside the answers.
    readonly property bool hasSide: !isNarrow && (wizard.picking || wizard.grouping)

    Page {
        id: page
        anchors { fill: parent; bottomMargin: bar.height }
        widest: 1340

        Item { // a phone has the title below this
            visible: screen.isNarrow
            width: parent.width
            height: 44
            PushButton {
                id: backButton
                look: "link"
                underlined: false
                height: 44
                width: 32
                font.pixelSize: 26
                text: "\u2039"
                Accessible.name: qsTr("Back")
                onClicked: App.previousQuestion()
            }
            Words {
                visible: !screen.wizard.changing
                anchors { left: backButton.right; right: skip.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                quiet: true
                text: qsTr("Step 2 of 3") + (screen.wizard.count > 1 ? " \u00b7 " + qsTr("%1 of %2").arg(screen.wizard.number).arg(screen.wizard.count) : "")
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font { pixelSize: 15; weight: Font.DemiBold }
            }
            PushButton {
                id: skip
                visible: screen.canSkip
                anchors.right: parent.right
                look: "link"
                underlined: false
                ink: Theme.ink
                height: 44
                text: qsTr("Skip the questions")
                onClicked: App.skipQuestions()
            }
        }
        Title {
            visible: screen.isNarrow
            text: top.title
            font.pixelSize: 24
        }
        PageTop {
            id: top
            visible: !screen.isNarrow
            title: screen.nothingNew ? qsTr("You already have this data") : screen.wizard.title
            back: screen.wizard.changing ? App.projectName : screen.wizard.number > 1 ? qsTr("Back") : qsTr("Import")
            backName: screen.wizard.changing ? qsTr("Back to the chart") : screen.wizard.number > 1 ? qsTr("Back to the question before")
                : qsTr("Back to importing")
            note: screen.wizard.changing ? "" : qsTr("Step 2 of 3")
                + (screen.wizard.count > 1 ? " \u00b7 " + qsTr("question %1 of %2").arg(screen.wizard.number).arg(screen.wizard.count) : "")
            onBackClicked: App.previousQuestion()
        }
        Words {
            visible: text !== ""
            quiet: true
            text: screen.nothingNew ? App.tidy.text : screen.wizard.text
        }
        DateCard { visible: screen.wizard.step === "date" }
        Item {
            width: parent.width
            height: Math.max(answers.height, side.visible ? side.height : 0)
            // Counts and not lists, so that a choice doesn't rebuild them and lose the focus.
            Column {
                id: answers
                readonly property var options: screen.wizard.options
                width: screen.isNarrow ? parent.width : Math.min(560, parent.width * 0.42)
                spacing: 8
                Repeater {
                    model: answers.options.length
                    Column {
                        id: answer
                        required property int index
                        readonly property var option: answers.options[index] ?? ({})
                        width: answers.width
                        spacing: 8
                        WizardOption {
                            text: answer.option.text ?? ""
                            hint: answer.option.hint ?? ""
                            chosen: answer.option.chosen ?? false
                            isUsual: answer.option.isUsual ?? false
                            onClicked: screen.wizard.choose(answer.option.key)
                        }
                        Loader { // a phone has no room beside it
                            active: screen.isNarrow && screen.wizard.picking && Boolean(answer.option.picks) && answer.option.chosen
                            visible: active
                            x: 16
                            width: parent.width - 16
                            sourceComponent: picks
                        }
                    }
                }
            }
            Card {
                id: side
                visible: screen.hasSide
                x: answers.width + 32
                width: parent.width - x
                Words {
                    visible: screen.wizard.picking
                    text: screen.wizard.pickTitle
                    font { pixelSize: 17; weight: Font.Bold }
                }
                Loader {
                    active: !screen.isNarrow && screen.wizard.picking
                    visible: active
                    width: parent.width
                    sourceComponent: picks
                }
                Loader {
                    active: !screen.isNarrow && screen.wizard.grouping
                    visible: active
                    width: parent.width
                    source: "GroupsEditor.qml"
                }
            }
        }
        // Made anew each time, so the names are those of the groups it starts with.
        Loader {
            width: parent.width
            active: screen.isNarrow && screen.wizard.grouping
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
    Component {
        id: picks
        PickFrom {
            list: screen.wizard.picks
            isOneOf: true
            onPicked: key => screen.wizard.choose(key)
            Binding {
                target: screen.wizard.picks
                property: "most"
                value: screen.isNarrow ? 3 : 8
            }
        }
    }
    // Always in sight, however long the question is.
    Rectangle {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 74 + screen.bottomEdge
        color: Theme.back
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Item {
            x: (parent.width - width) / 2
            y: 12
            width: Math.min(page.widest, parent.width - 2 * page.margin)
            height: 50
            PushButton {
                id: cancel
                visible: !screen.nothingNew
                height: 50
                text: screen.wizard.changing || screen.wizard.number === 1 ? qsTr("Cancel") : qsTr("Back")
                onClicked: App.previousQuestion()
            }
            PushButton {
                visible: !screen.isNarrow && screen.canSkip
                anchors { right: next.left; rightMargin: 24 }
                look: "link"
                underlined: false
                ink: Theme.ink
                height: 50
                text: qsTr("Skip the questions")
                onClicked: App.skipQuestions()
            }
            PushButton {
                id: next
                anchors.right: parent.right
                look: "main"
                height: 50
                width: screen.isNarrow ? parent.width - (cancel.visible ? cancel.width + 10 : 0) : Math.max(160, implicitWidth)
                enabled: screen.wizard.ready
                text: screen.nothingNew ? qsTr("Back to the chart") : screen.wizard.changing ? qsTr("Use this")
                    : screen.wizard.number < screen.wizard.count || screen.wizard.step === "date" ? qsTr("Next") : qsTr("Done")
                onClicked: App.nextQuestion()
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
