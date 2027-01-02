// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// One thing from memory: what it says, changing it, and the question before it counts.
Page {
    id: page

    readonly property string step: App.memory.step
    readonly property var one: App.memory.one
    readonly property var question: step === "question" ? App.memory.question : ({})

    onStepChanged: contentY = 0

    readonly property bool isWide: width >= 900
    readonly property real half: isWide ? (Math.min(widest, width - 2 * margin) - 24) / 2 : Math.min(widest, width - 2 * margin)
    widest: 1340

    PageTop {
        isNarrow: page.width < 700
        title: page.step === "question" ? qsTr("Count something from memory?")
            : page.step === "one" ? qsTr("From memory")
            : page.one.key !== undefined ? qsTr("Change it") : qsTr("Something from memory")
        back: page.step === "question" || (page.step === "form" && page.one.key !== undefined && App.memory.from !== "log")
            ? qsTr("Back") : App.memory.from === "log" ? qsTr("Log a new entry")
            : App.memory.from === "data" ? qsTr("Manage data") : qsTr("Chart")
        onBackClicked: App.memory.back()
    }

    Column {
        visible: page.step === "one"
        width: parent.width
        spacing: 12
        Words {
            text: page.one.text ?? ""
            font { pixelSize: 20; weight: Font.Bold }
        }
        Words {
            quiet: true
            text: (page.one.dates ?? "") + ". " + (page.one.about ? qsTr("About %1.").arg(page.one.about) : "")
        }
        Card {
            Words {
                text: qsTr("Background only")
                font { pixelSize: 18; weight: Font.Bold }
            }
            Words {
                text: page.one.shown ?? true
                    ? qsTr("It shows on the chart. No answer uses it, and it never fills in days without records.")
                    : qsTr("It is hidden from the chart of this project. No answer uses it.")
            }
            Flow {
                width: parent.width
                spacing: 10
                PushButton {
                    text: qsTr("Change it")
                    onClicked: App.memory.change()
                }
                PushButton {
                    text: page.one.shown ?? true ? qsTr("Hide from the chart") : qsTr("Show on the chart")
                    onClicked: App.memory.setShown(!page.one.shown)
                }
                PushButton {
                    text: qsTr("Delete")
                    onClicked: App.memory.remove()
                }
            }
        }
        Words {
            id: whyNot
            visible: text !== ""
            quiet: true
            text: page.step === "one" ? App.memory.whyNot : ""
        }
        PushButton {
            visible: whyNot.text === ""
            look: "link"
            text: qsTr("Count it in one comparison\u2026")
            onClicked: App.memory.ask()
        }
    }

    Loader {
        active: page.step === "form"
        visible: active
        width: parent.width
        sourceComponent: MemoryForm {}
    }

    Loader {
        active: page.step === "question"
        visible: active
        width: parent.width
        sourceComponent: Flow {
            spacing: 24
            Rectangle {
                width: page.half
                height: warning.height + 32
                radius: 20
                color: "transparent"
                border { width: 2; color: Theme.up }
                Column {
                    id: warning
                    x: 18
                    y: 16
                    width: parent.width - 36
                    spacing: 6
                    Words {
                        text: qsTr("Memory is often wrong")
                        font { pixelSize: 18; weight: Font.Bold }
                    }
                    Words {
                        text: qsTr("People don't remember a stretch of time very well. How you feel today and a few strong days can color the rest.")
                    }
                }
            }
            Column {
                width: page.half
                spacing: 14
                Words { text: qsTr("You would compare %1 on these days:").arg(page.question.measure ?? "") }
                Card {
                    Words {
                        text: qsTr("Days you describe as %1: %2").arg(page.one.text ?? "").arg(page.question.inside ?? 0)
                        font.weight: Font.Bold
                    }
                    Words {
                        text: qsTr("Other days, which you said nothing about: %1").arg(page.question.others ?? 0)
                        font.weight: Font.Bold
                    }
                    Words {
                        visible: text !== ""
                        quiet: true
                        text: page.question.leftOut ?? ""
                    }
                }
                Words { text: qsTr("It counts in this one answer. Next time, the app asks again.") }
                Tick {
                    id: understood
                    text: qsTr("I understand this is my memory, not a record")
                }
                Flow {
                    width: parent.width
                    spacing: 12
                    PushButton {
                        look: "main"
                        text: qsTr("Keep it as background")
                        onClicked: App.memory.back()
                    }
                    PushButton {
                        height: 54
                        enabled: understood.checked
                        text: qsTr("Count it this once")
                        onClicked: App.memory.count()
                    }
                }
            }
        }
    }
}
