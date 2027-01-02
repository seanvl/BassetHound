// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// Writing down what the user remembers, and roughly when it was.
Column {
    id: form

    readonly property bool isWide: width >= 850
    readonly property var now: App.memory.form
    readonly property var errors: App.memory.errors
    readonly property var choices: App.memory.aboutChoices
    // With many, the first few and the one that is chosen.
    readonly property bool isLong: choices.length > 9
    readonly property var inSight: isLong ? choices.filter((choice, index) => index < 4 || choice.key === now.about) : choices
    readonly property string aboutName: App.memory.aboutChoices.find(choice => choice.key === now.about)?.name ?? ""

    spacing: 14

    // The boxes follow the buttons, but what the user is typing stays as it is.
    function fill() {
        if (words.text !== now.text)
            words.text = now.text
        if (first.text !== now.first)
            first.text = now.first
        if (last.text !== now.last)
            last.text = now.last
    }
    onNowChanged: fill()
    Component.onCompleted: fill()

    Words {
        quiet: true
        text: qsTr("For a stretch of time you remember but didn't record. It shows on the chart as background, and is left out of every answer.")
    }
    Flow {
        width: parent.width
        spacing: form.isWide ? 24 : form.spacing
        readonly property real half: form.isWide ? (width - spacing) / 2 : width
        Column {
            width: parent.half
            spacing: form.spacing
            Card {
                Field {
                    id: words
                    width: parent.width
                    label: qsTr("In your own words")
                    placeholder: qsTr("Such as I have been sleeping well")
                    input.maximumLength: 80
                    error: form.errors.text ?? ""
                    onEdited: text => App.memory.enter("text", text)
                }
            }
            Rectangle {
                width: parent.width
                height: dates.height + 32
                radius: 20
                color: Theme.dateFill
                border { width: 1.5; color: Theme.dateLine }
                Column {
                    id: dates
                    x: 18
                    y: 16
                    width: parent.width - 36
                    spacing: 12
                    Words {
                        quiet: true
                        font.pixelSize: 14
                        text: qsTr("Roughly when? It doesn't need to be exact.")
                    }
                    Flow {
                        width: parent.width
                        spacing: 8
                        Repeater {
                            model: [[14, qsTr("Last 2 weeks")], [30, qsTr("Last month")], [91, qsTr("Last 3 months")]]
                            PushButton {
                                required property var modelData
                                text: modelData[1]
                                fill: Theme.back
                                chosen: { form.now; return App.memory.isLast(modelData[0]) }
                                onClicked: App.memory.enterLast(modelData[0])
                            }
                        }
                    }
                    Row {
                        width: parent.width
                        spacing: 12
                        Field {
                            id: first
                            width: (parent.width - 12) / 2
                            label: qsTr("From")
                            error: form.errors.first ?? ""
                            onEdited: text => App.memory.enter("first", text)
                        }
                        Field {
                            id: last
                            visible: !form.now.stillGoing
                            width: (parent.width - 12) / 2
                            label: qsTr("To")
                            error: form.errors.last ?? ""
                            onEdited: text => App.memory.enter("last", text)
                        }
                    }
                    Tick {
                        text: qsTr("Still going")
                        checked: form.now.stillGoing ?? false
                        onToggled: App.memory.enter("stillGoing", checked)
                    }
                    Words {
                        visible: form.now.stillGoing ?? false
                        quiet: true
                        font.pixelSize: 14
                        text: qsTr("The band grows only when you say it is still true. The app asks when you log something.")
                    }
                }
            }
        }
        Column {
            width: parent.half
            spacing: form.spacing
            Card {
                Words {
                    quiet: true
                    font.pixelSize: 14
                    text: qsTr("Is it about something you track?")
                }
                Flow {
                    width: parent.width
                    spacing: 8
                    Repeater {
                        model: form.inSight
                        PushButton {
                            required property var modelData
                            width: Math.min(implicitWidth, parent.width)
                            text: modelData.name
                            chosen: form.now.about === modelData.key
                            onClicked: App.memory.enter("about", modelData.key)
                        }
                    }
                    PushButton {
                        visible: form.isLong
                        text: qsTr("Choose from all %1").arg(form.choices.length - 1)
                        onClicked: all.open()
                    }
                }
                Words {
                    quiet: true
                    text: form.now.about ? qsTr("On days with records of %1, the records are used, never your memory.").arg(form.aboutName)
                                         : qsTr("If you pick one, its records are always used before your memory.")
                }
            }
            Tick {
                text: qsTr("Only in this project")
                checked: form.now.onlyHere ?? false
                onToggled: App.memory.enter("onlyHere", checked)
            }
        }
    }
    Flow {
        width: parent.width
        spacing: 12
        PushButton {
            look: "main"
            text: qsTr("Save as background")
            onClicked: App.memory.save()
        }
        PushButton {
            height: 54
            text: qsTr("Cancel")
            onClicked: App.memory.back()
        }
    }
    ChoiceSheet {
        id: all
        heading: qsTr("What is it about?")
        options: form.choices.slice(1).map(choice => choice.name)
        onChosen: name => App.memory.enter("about", form.choices.find((choice, index) => index > 0 && choice.name === name).key)
    }
}
