// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The recipes for Apple Health: which one this project uses, what the others would change, what
// is wrong with a file, changing one, and the guide.
Page {
    id: page

    readonly property var chosen: App.recipes.chosen
    readonly property bool isLooking: chosen.key !== ""

    readonly property bool isEditing: App.recipes.editing.key !== ""
    property bool isReading: false // the guide
    readonly property bool isList: !isLooking && !isEditing && !isReading

    onIsLookingChanged: contentY = 0
    onIsEditingChanged: contentY = 0
    onIsReadingChanged: contentY = 0
    // The user may have been in the folder in the meantime.
    Connections {
        target: Qt.application
        function onStateChanged() {
            if (Qt.application.state === Qt.ApplicationActive)
                App.recipes.look()
        }
    }

    PushButton {
        look: "link"
        text: "\u2039 " + (page.isList ? qsTr("Manage data") : qsTr("Recipes"))
        onClicked: {
            if (page.isReading)
                page.isReading = false
            else if (page.isEditing)
                App.recipes.edit("")
            else if (page.isLooking)
                App.recipes.choose("")
            else
                App.leaveRecipes()
        }
    }
    Title {
        text: page.isReading ? App.recipes.guide[0].title
            : page.isEditing ? App.recipes.editing.name
            : page.isLooking ? page.chosen.name : qsTr("Recipes for Apple Health")
    }
    Loader {
        active: page.isReading
        visible: active
        width: parent.width
        sourceComponent: RecipeGuide {}
    }
    Loader {
        active: page.isEditing && !page.isReading
        visible: active
        width: parent.width
        sourceComponent: RecipeEditor {}
    }

    Column {
        visible: page.isList
        width: parent.width
        spacing: 14
        Words {
            quiet: true
            text: qsTr("A recipe says how this project reads your data, such as when a night starts. Other projects "
                     + "and your records stay the same.")
        }
        PushButton {
            look: "link"
            text: qsTr("How to make your own recipe")
            onClicked: page.isReading = true
        }
        ErrorText { text: App.recipes.problem }
        Words {
            visible: text !== ""
            text: App.recipes.message
            font.weight: Font.Bold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        PushButton {
            visible: App.recipes.canUndo
            text: qsTr("Undo")
            onClicked: App.recipes.undo()
        }
        Card {
            visible: !App.recipes.current.hasFile
            Words {
                text: App.recipes.current.name
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                quiet: true
                text: App.recipes.current.about
            }
            Words { text: qsTr("This project uses it, and has a copy of its own. There is no file just like it in "
                           + "the folder.") }
            PushButton {
                text: qsTr("Save it as a file")
                onClicked: copy.openFor("", App.recipes.current.name)
            }
        }
        Card {
            visible: App.recipes.choices.length > 0
            Words {
                text: qsTr("What you chose in this project")
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Repeater {
                model: App.recipes.choices
                Words {
                    required property string modelData
                    text: modelData
                }
            }
            Words {
                quiet: true
                text: qsTr("Save these as a recipe to use them in other projects. Names you typed are saved in "
                         + "the file.")
            }
            PushButton {
                text: qsTr("Save these choices")
                onClicked: copy.openForChoices()
            }
        }
        Repeater {
            model: App.recipes.files
            Card {
                id: card
                required property var modelData
                Words {
                    text: card.modelData.name
                    font { pixelSize: 21; weight: Font.ExtraBold }
                }
                Words {
                    quiet: true
                    text: (card.modelData.about === "" ? "" : card.modelData.about + "\n") + card.modelData.file
                }
                Repeater {
                    model: card.modelData.mistakes
                    ErrorText {
                        required property string modelData
                        text: modelData
                    }
                }
                Words {
                    visible: text !== ""
                    text: card.modelData.state
                    font.weight: card.modelData.isUsed ? Font.Bold : Font.Normal
                }
                Flow {
                    visible: card.modelData.mistakes.length === 0
                    width: parent.width
                    spacing: 10
                    PushButton {
                        visible: !card.modelData.isUsed
                        text: qsTr("See what changes")
                        Accessible.name: qsTr("See what changes with %1").arg(card.modelData.name)
                        onClicked: App.recipes.choose(card.modelData.key)
                    }
                    PushButton {
                        visible: !card.modelData.isBuiltIn
                        text: qsTr("Change it")
                        Accessible.name: qsTr("Change %1").arg(card.modelData.name)
                        onClicked: App.recipes.edit(card.modelData.key)
                    }
                    PushButton {
                        text: qsTr("Make my own copy")
                        Accessible.name: qsTr("Make my own copy of %1").arg(card.modelData.name)
                        onClicked: copy.openFor(card.modelData.key, "")
                    }
                }
            }
        }
        Words {
            quiet: true
            text: qsTr("The files are in %1. You can also change those in My recipes with any text editor. A project keeps "
                     + "a copy of the recipe it uses, so a changed file counts only after you choose it again.")
                .arg(App.recipes.folder)
        }
        Flow {
            width: parent.width
            spacing: 10
            PushButton {
                visible: Qt.platform.os !== "ios" && Qt.platform.os !== "android"
                text: qsTr("Open the folder")
                onClicked: App.recipes.openFolder()
            }
            PushButton {
                text: qsTr("Look again")
                onClicked: App.recipes.look()
            }
        }
    }

    Column {
        visible: page.isLooking && !page.isReading && !page.isEditing
        width: parent.width
        spacing: 14
        Words {
            visible: page.chosen.changes.length === 0
            text: qsTr("It has the same rules as the recipe that this project uses now.")
        }
        Card {
            visible: page.chosen.changes.length > 0
            Words {
                text: qsTr("Rules that change")
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Repeater {
                model: page.chosen.changes
                Words {
                    required property string modelData
                    text: modelData
                }
            }
        }
        Card {
            visible: page.chosen.days.length > 0 || page.chosen.hint !== ""
            Words {
                text: qsTr("What that does in this project")
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Repeater {
                model: page.chosen.days
                Words {
                    required property string modelData
                    text: modelData
                }
            }
            Words {
                visible: text !== ""
                text: page.chosen.hint
            }
        }
        Card {
            visible: page.chosen.later.length > 0
            Words {
                text: qsTr("Rules that do nothing yet")
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                quiet: true
                text: qsTr("These are about data that comes in, which all projects share. For now, the app follows the "
                         + "built-in recipe there.")
            }
            Repeater {
                model: page.chosen.later
                Words {
                    required property string modelData
                    text: modelData
                }
            }
        }
        Words {
            quiet: true
            text: qsTr("Your records stay as they are, and you can go back at any time.")
        }
        Flow {
            width: parent.width
            spacing: 12
            PushButton {
                look: "main"
                text: qsTr("Use it in this project")
                onClicked: App.recipes.use()
            }
            PushButton {
                height: 54
                text: qsTr("Cancel")
                onClicked: App.recipes.choose("")
            }
        }
    }

    Sheet {
        id: copy
        property string key
        property bool isForChoices: false
        function openForChoices() {
            openFor("", "")
            isForChoices = true
        }
        function openFor(key, name) {
            copy.key = key
            isForChoices = false
            field.text = name
            field.error = ""
            open()
        }
        function save() {
            field.error = isForChoices ? App.recipes.saveChoices(field.text) : App.recipes.copy(copy.key, field.text)
            if (field.error === "")
                close()
        }
        Words {
            text: qsTr("Save it in My recipes")
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        Field {
            id: field
            width: parent.width
            label: qsTr("Name")
            placeholder: qsTr("Such as Nights from 8 PM")
            onEdited: error = ""
            onAccepted: copy.save()
        }
        PushButton {
            look: "main"
            width: parent.width
            text: qsTr("Save")
            onClicked: copy.save()
        }
        PushButton {
            width: parent.width
            text: qsTr("Cancel")
            onClicked: copy.close()
        }
    }
}
