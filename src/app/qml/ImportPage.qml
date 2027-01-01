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
        visible: !App.hasData
        text: qsTr("Start with a file you already have. Every record needs a date, and that is all.")
    }
    OfferedCard {}
    Card {
        id: health
        visible: App.hasHealth
        readonly property var known: App.log.sources.find(source => source.isHealth)
        property bool choosing: !known // what to bring in
        Words {
            text: qsTr("Apple Health")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            visible: Boolean(health.known)
            quiet: true
            text: !health.known ? "" : qsTr("This project has %1. The newest is from %2.")
                .arg(health.known.holds).arg(health.known.newest)
        }
        PushButton {
            look: "main"
            visible: Boolean(health.known)
            enabled: !App.healthLoading
            text: App.healthLoading ? qsTr("Reading") : qsTr("Check for new data")
            onClicked: App.checkHealth()
        }
        HealthSaving {
            visible: health.known?.savable ?? false
            width: parent.width
        }
        PushButton {
            visible: !health.choosing
            text: qsTr("Choose what to bring in")
            onClicked: health.choosing = true
        }
        Words {
            visible: health.choosing
            quiet: true
            text: qsTr("Pick what to bring in. Your device then asks whether you allow it. Reading "
                     + "changes nothing there, and the app does not send what you bring in anywhere.")
        }
        Flow {
            visible: health.choosing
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
            visible: health.choosing && medications.checked
            quiet: true
            text: qsTr("Doses you marked as taken or skipped. This needs iOS or iPadOS 26. The first time, your "
                     + "device asks which medications the app may read. Later you can change that in the Health app.")
        }
        PushButton {
            look: health.known ? "plain" : "main"
            visible: health.choosing
            enabled: !App.healthLoading && (mood.checked || sleep.checked || steps.checked || medications.checked)
            text: App.healthLoading ? qsTr("Reading") : qsTr("Read from Apple Health")
            onClicked: App.importHealth(mood.checked, sleep.checked, steps.checked, medications.checked)
        }
    }
    Repeater {
        model: App.log.sources.filter(source => !source.isHealth)
        Card {
            id: known
            required property var modelData
            Words {
                text: known.modelData.name
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words {
                quiet: true
                text: qsTr("This project has %1. The newest is from %2.").arg(known.modelData.holds).arg(known.modelData.newest)
                    + " " + qsTr("The app can't check a file by itself, so choose a newer copy. Only what is new is added.")
            }
            PushButton {
                text: qsTr("Choose a newer file")
                onClicked: files.open()
            }
        }
    }
    Card {
        Words {
            text: App.log.sources.length > 0 ? qsTr("Something else") : qsTr("A CSV file")
            font { pixelSize: 21; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: (App.log.sources.length > 0 ? qsTr("A CSV file.") + " " : "") + qsTr("The first line names the columns, and each line after it is one record. Most "
                     + "spreadsheets and apps can save one.")
        }
        PushButton {
            look: App.log.sources.length > 0 ? "plain" : "main"
            text: qsTr("Choose a file")
            onClicked: files.open()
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
