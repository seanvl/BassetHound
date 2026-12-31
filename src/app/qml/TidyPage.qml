// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Page {
    id: page

    TopBar { stage: 1 }
    Title {
        text: App.nothingNew ? qsTr("You already have this data")
            : App.importing ? qsTr("Did the app guess right?") : qsTr("Your data")
        topPadding: 12
    }
    Words {
        quiet: true
        font.pixelSize: 18
        text: App.tidyText
    }
    PushButton {
        look: "main"
        visible: App.nothingNew
        text: qsTr("Back to the chart")
        onClicked: App.finishTidy()
    }

    Card {
        visible: App.dateOrders.length > 0
        Words {
            text: qsTr("Which way are the dates written?")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("Every date in this file could be read two ways. The first one is one of these:")
        }
        Flow {
            width: parent.width
            spacing: 10
            Repeater {
                model: App.dateOrders
                PushButton {
                    required property int index
                    required property string modelData
                    text: modelData
                    chosen: App.dateOrder === index
                    onClicked: App.dateOrder = index
                }
            }
        }
    }

    Card {
        visible: App.mainChoices.length > 1 && !App.nothingNew
        Words {
            text: qsTr("What should the chart open on?")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Flow {
            width: parent.width
            spacing: 10
            Repeater {
                model: App.mainChoices
                PushButton {
                    required property var modelData
                    text: modelData.name === "" ? qsTr("(no name)") : modelData.name
                    chosen: App.mainKey === modelData.key
                    onClicked: App.mainKey = modelData.key
                }
            }
        }
    }

    Repeater {
        model: App.columns
        ColumnCard { onDeleteAsked: remove.ask(key, name) }
    }

    Card {
        visible: App.importing
        Words {
            text: qsTr("Dates")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: App.dateText
        }
        Choice {
            width: Math.min(320, parent.width)
            label: qsTr("Column that holds the dates")
            options: App.dateColumns
            current: App.dateColumn
            onChosen: index => App.dateColumn = index
        }
    }

    Words {
        visible: App.mainChoices.length === 0
        text: qsTr("The chart needs something measured, such as mood or any set of numbers. You can save "
                 + "this now and bring one in later.")
    }
    ErrorText { text: App.tidyError }
    Flow {
        visible: !App.nothingNew
        width: parent.width
        spacing: 12
        PushButton {
            look: "main"
            text: App.importing ? qsTr("Looks right, import it") : qsTr("Save")
            onClicked: App.finishTidy()
        }
        PushButton {
            text: qsTr("Cancel")
            height: 54
            onClicked: App.cancelTidy()
        }
    }

    AskDialog {
        id: remove
        property string key
        property string name
        function ask(key, name) {
            remove.key = key
            remove.name = name === "" ? qsTr("(no name)") : name
            open()
        }
        heading: qsTr("Delete %1?").arg(name)
        body: qsTr("This deletes its records from this project right away. It cannot be undone. The "
                 + "file you imported is not touched. To hide it but keep the records, treat it as "
                 + "\u201cLeave it out\u201d instead.")
        action: qsTr("Delete data set")
        onAgreed: App.deleteDataSet(key)
    }
}
