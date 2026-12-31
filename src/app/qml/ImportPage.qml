// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Dialogs
import BassetHound

Page {
    id: page

    TopBar { stage: 0 }
    Title {
        text: App.hasData ? qsTr("Import data") : qsTr("Bring in your data")
        topPadding: 12
    }
    Words {
        quiet: true
        font.pixelSize: 18
        text: qsTr("Start with a file you already have. Every record needs a date, and that is all.")
    }
    Card {
        Words {
            text: qsTr("A CSV file")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("The first line names the columns, and each line after it is one record. Most "
                     + "spreadsheets and apps can save one.")
        }
        PushButton {
            look: "main"
            text: qsTr("Choose a file")
            onClicked: files.open()
        }
    }
    Card {
        visible: App.hasHealth
        Words {
            text: qsTr("Apple Health")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("Pick what to bring in. Your device then asks whether you allow it. The app only reads "
                     + "these, and they stay on this device.")
        }
        Flow {
            width: parent.width
            spacing: 8
            PushButton {
                id: mood
                text: qsTr("Mood")
                checkable: true
                checked: true
                chosen: checked
            }
            PushButton {
                id: sleep
                text: qsTr("Sleep")
                checkable: true
                checked: true
                chosen: checked
            }
            PushButton {
                id: steps
                text: qsTr("Steps")
                checkable: true
                checked: true
                chosen: checked
            }
            PushButton {
                id: medications
                text: qsTr("Medications")
                checkable: true
                chosen: checked
            }
        }
        Words {
            visible: medications.checked
            quiet: true
            text: qsTr("Doses you marked as taken or skipped. This needs iOS or iPadOS 26, and your device asks "
                     + "which medications the app may read.")
        }
        PushButton {
            look: "main"
            enabled: !App.healthLoading && (mood.checked || sleep.checked || steps.checked || medications.checked)
            text: App.healthLoading ? qsTr("Reading") : qsTr("Read from Apple Health")
            onClicked: App.importHealth(mood.checked, sleep.checked, steps.checked, medications.checked)
        }
    }
    Card {
        visible: !App.hasData // it has a button of its own by then
        Words {
            text: qsTr("Or log it by hand")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("One tap a day is enough, such as happy or not. You can bring in a file later.")
        }
        PushButton {
            text: qsTr("Start logging")
            onClicked: App.showLog()
        }
    }
    PushButton {
        look: "link"
        visible: App.hasData
        text: qsTr("Back to the chart")
        onClicked: App.showChart()
    }

    FileDialog {
        id: files
        title: qsTr("Choose a CSV file")
        nameFilters: [qsTr("CSV and text files (*.csv *.tsv *.txt)"), qsTr("All files (*)")]
        onAccepted: App.importFile(selectedFile)
    }
}
