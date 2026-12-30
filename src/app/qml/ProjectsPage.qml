// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

Page {
    id: page

    readonly property bool first: App.projects.length === 0

    Title { text: page.first ? qsTr("Basset Hound") : qsTr("Projects") }
    Words {
        quiet: true
        font.pixelSize: 18
        text: page.first
            ? qsTr("Bring in records that have a date, tidy them up, and see them on one chart. "
                 + "Everything stays on this device.")
            : qsTr("Each project keeps its own data.")
    }
    ErrorText { text: App.notice }

    Repeater {
        model: App.projects
        Card {
            id: card
            required property var modelData
            Words {
                text: card.modelData.name
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                quiet: true
                text: card.modelData.holds === "" ? qsTr("Nothing in it yet") : card.modelData.holds
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            Row {
                spacing: 10
                PushButton {
                    text: qsTr("Open")
                    chosen: true
                    Accessible.name: qsTr("Open %1").arg(card.modelData.name)
                    onClicked: App.openProject(card.modelData.id)
                }
                PushButton {
                    text: qsTr("Delete")
                    Accessible.name: qsTr("Delete %1").arg(card.modelData.name)
                    onClicked: remove.ask(card.modelData)
                }
            }
        }
    }

    Card {
        Words {
            text: page.first ? qsTr("Start a project") : qsTr("Start another project")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Field {
            id: name
            width: parent.width
            label: qsTr("Name")
            placeholder: qsTr("Such as My mood")
            onEdited: error = ""
            onAccepted: create.clicked()
        }
        PushButton {
            id: create
            look: "main"
            text: qsTr("Create project")
            onClicked: name.error = App.createProject(name.text)
        }
    }
    PushButton {
        look: "link"
        text: qsTr("Try it with made-up data")
        onClicked: App.openSample()
    }

    AskDialog {
        id: remove
        property var project: ({})
        function ask(which) {
            project = which
            open()
        }
        heading: qsTr("Delete %1?").arg(project.name)
        body: project.holds ? qsTr("This also deletes the data in it: %1. It cannot be undone. The files "
                                 + "you imported are not touched.").arg(project.holds)
                            : qsTr("There is no data in it. This cannot be undone.")
        action: qsTr("Delete project")
        onAgreed: App.deleteProject(project.id)
    }
}
