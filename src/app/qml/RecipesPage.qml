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

    readonly property bool isNarrow: width < 700
    readonly property bool isWide: width >= 1000 // room for cards side by side
    widest: 1340
    covered: bar.visible ? 74 : 0

    PageTop {
        isNarrow: page.isNarrow
        title: page.isReading ? App.recipes.guide[0].title
            : page.isEditing ? App.recipes.editing.name
            : page.isLooking ? page.chosen.name : qsTr("Recipes for Apple Health")
        back: page.isList ? qsTr("Manage data") : qsTr("Recipes")
        onBackClicked: {
            if (page.isReading)
                page.isReading = false
            else if (page.isEditing)
                App.recipes.edit("")
            else if (page.isLooking)
                App.recipes.choose("")
            else
                App.leaveRecipes()
        }
        PushButton {
            visible: !page.isReading
            width: 44
            height: 44
            leftPadding: 0
            text: "?"
            Accessible.name: qsTr("How to make your own recipe")
            onClicked: page.isReading = true
        }
    }
    Loader {
        active: page.isReading
        visible: active
        width: parent.width
        sourceComponent: RecipeGuide { columns: page.isWide ? 2 : 1 }
    }
    Loader {
        active: page.isEditing && !page.isReading
        visible: active
        width: parent.width
        sourceComponent: RecipeEditor { columns: page.width >= 1000 ? 3 : page.isNarrow ? 1 : 2 }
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
        ErrorText { text: App.recipes.problem }
        Item {
            visible: App.recipes.message !== "" || App.recipes.canUndo
            width: parent.width
            height: Math.max(44, said.height)
            Words {
                id: said
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width - undo.width - 16)
                text: App.recipes.message
                font.weight: Font.Bold
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            PushButton {
                id: undo
                visible: App.recipes.canUndo
                x: said.width + 16
                anchors.verticalCenter: parent.verticalCenter
                height: 44
                text: qsTr("Undo")
                onClicked: App.recipes.undo()
            }
        }
        Column {
            width: parent.width
            RecipeRow {
                visible: !App.recipes.current.hasFile
                name: App.recipes.current.name
                about: App.recipes.current.about
                state: qsTr("This project uses it, and has a copy of its own. There is no file just like it in the folder.")
                isUsed: true
                action: qsTr("Save it as a file")
                onActed: copy.openFor("", App.recipes.current.name)
            }
            Repeater {
                model: App.recipes.files
                RecipeRow {
                    id: row
                    required property var modelData
                    readonly property bool isRight: modelData.mistakes.length === 0
                    name: modelData.name
                    about: (modelData.about === "" ? "" : modelData.about + " \u00b7 ") + modelData.file
                    state: modelData.state
                    isUsed: modelData.isUsed
                    mistakes: modelData.mistakes
                    action: isRight && !modelData.isUsed ? qsTr("See what changes") : ""
                    others: !isRight ? [] : [modelData.isBuiltIn ? null : {key: "edit", text: qsTr("Change it")},
                        {key: "copy", text: qsTr("Make my own copy")}].filter(one => one !== null)
                    onActed: App.recipes.choose(modelData.key)
                    onChosen: key => key === "edit" ? App.recipes.edit(modelData.key) : copy.openFor(modelData.key, "")
                }
            }
        }
        Card {
            visible: App.recipes.choices.length > 0
            Words {
                text: qsTr("What you chose in this project")
                font { pixelSize: 18; weight: Font.Bold }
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
                font.pixelSize: 15
                text: qsTr("Save these as a recipe to use them in other projects. Names you typed are saved in "
                         + "the file.")
            }
            PushButton {
                text: qsTr("Save these choices")
                onClicked: copy.openForChoices()
            }
        }
        Words {
            quiet: true
            font.pixelSize: 15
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

    component Lines: Card {
        id: lines
        property string title
        property string about: ""
        property var texts: []
        visible: texts.length > 0
        Words {
            text: lines.title
            font { pixelSize: 18; weight: Font.Bold }
        }
        Words {
            visible: text !== ""
            quiet: true
            font.pixelSize: 15
            text: lines.about
        }
        Repeater {
            model: lines.texts
            Words {
                required property string modelData
                text: modelData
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
        Flow {
            id: cards
            readonly property int shown: [rules, effect, later].filter(card => card.visible).length
            readonly property real each: page.isWide && shown > 0 ? (width - (shown - 1) * spacing) / shown : width
            width: parent.width
            spacing: 14
            Lines {
                id: rules
                width: cards.each
                title: qsTr("Rules that change")
                texts: page.chosen.changes
            }
            Lines {
                id: effect
                width: cards.each
                title: qsTr("What that does in this project")
                texts: page.chosen.days.concat(page.chosen.hint === "" ? [] : [page.chosen.hint])
            }
            Lines {
                id: later
                width: cards.each
                title: qsTr("Rules that do nothing yet")
                about: qsTr("These are about data that comes in, which all projects share. For now, the app follows the "
                          + "built-in recipe there.")
                texts: page.chosen.later
            }
        }
        Words {
            quiet: true
            text: qsTr("Your records stay as they are, and you can go back at any time.")
        }
    }
    BottomBar {
        id: bar
        page: page
        visible: (page.isLooking || page.isEditing) && !page.isReading
        action: page.isEditing ? qsTr("Save") : page.isNarrow ? qsTr("Use it here") : qsTr("Use it in this project")
        canAct: !page.isEditing || App.recipes.editing.error === ""
        onAgreed: page.isEditing ? App.recipes.saveEdited() : App.recipes.use()
        onCancelled: page.isEditing ? App.recipes.edit("") : App.recipes.choose("")
    }

    Sheet {
        id: copy
        title: qsTr("Save it in My recipes")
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
        Field {
            id: field
            width: parent.width
            label: qsTr("Name")
            placeholder: qsTr("Such as Nights from 8 PM")
            onEdited: error = ""
            onAccepted: copy.save()
        }

        footer: [
            PushButton {
                look: "main"
                height: 46
                font.pixelSize: 16
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Save")
                onClicked: copy.save()
            },
            PushButton {
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Cancel")
                onClicked: copy.close()
            }
        ]
    }
}
