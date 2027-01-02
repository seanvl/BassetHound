// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// Changes the rules of a recipe of the user's own. The file stays as it is until they are saved.
Column {
    id: editor

    property int columns: 1 // of settings
    readonly property var recipe: App.recipes.editing

    spacing: 14

    Words {
        quiet: true
        text: qsTr("These are the rules that count in a project. Nothing changes in your projects until you choose the "
                 + "recipe again. For groups of moods, use Save these choices in the list of recipes.")
    }
    Repeater {
        model: App.recipes.editingItems
        Card {
            id: item
            required property var modelData
            Words {
                text: item.modelData.name
                font { pixelSize: 18; weight: Font.Bold }
            }
            Flow {
                id: settings
                width: parent.width
                spacing: 14
                Repeater {
                    model: item.modelData.settings
                    Column {
                        id: rule
                        required property var modelData
                        readonly property string kind: modelData.kind
                        property string value: modelData.value
                        property var picked: modelData.picked
                        function enter(value) {
                            App.recipes.enter(modelData.item, modelData.setting, value)
                        }
                        width: (settings.width - (editor.columns - 1) * settings.spacing) / editor.columns
                        spacing: 4
                        Choice {
                            visible: rule.kind === "choice"
                            width: parent.width
                            label: rule.modelData.label
                            options: rule.modelData.options
                            current: options.indexOf(rule.value)
                            onChosen: index => {
                                rule.value = options[index]
                                rule.enter(rule.value)
                            }
                        }
                        Words {
                            visible: rule.kind === "several"
                            quiet: true
                            font.pixelSize: 14
                            text: rule.modelData.label
                        }
                        Flow {
                            visible: rule.kind === "several"
                            width: parent.width
                            spacing: 16
                            Repeater {
                                model: rule.kind === "several" ? rule.modelData.options : []
                                Tick {
                                    required property string modelData
                                    text: modelData
                                    checked: rule.picked.includes(modelData)
                                    Accessible.name: rule.modelData.label + ", " + modelData
                                    onToggled: {
                                        rule.picked = rule.modelData.options.filter(option => option === modelData
                                            ? checked : rule.picked.includes(option))
                                        rule.enter(rule.picked.join("|"))
                                    }
                                }
                            }
                        }
                        Field {
                            id: field
                            visible: rule.kind === "time" || rule.kind === "number" || rule.kind === "text"
                            width: parent.width
                            label: rule.modelData.label
                                + (rule.modelData.hint === "" ? "" : ". " + rule.modelData.hint)
                            onEdited: text => rule.enter(text)
                            Component.onCompleted: text = rule.modelData.value
                        }
                        // Words that may be there in place of a number.
                        PushButton {
                            visible: rule.kind === "number" && rule.modelData.options.length > 0
                                     && field.text !== rule.modelData.options[0]
                            width: Math.min(implicitWidth, parent.width)
                            text: rule.modelData.options[0] ?? ""
                            onClicked: {
                                field.text = rule.modelData.options[0]
                                rule.enter(field.text)
                            }
                        }
                    }
                }
            }
        }
    }
    ErrorText { text: editor.recipe.error }
}
