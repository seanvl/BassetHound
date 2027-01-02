// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import QtQuick.Dialogs
import BassetHound

// The ways to bring data into the open project, side by side where there is room.
Page {
    id: page

    readonly property bool isNarrow: width < 700
    readonly property bool hasOffer: App.offerList.total > 0
    readonly property var files: App.log.sources.filter(source => !source.isHealth)
    readonly property bool byHand: !App.hasData // it has a button of its own by then
    // What the left side has without a health app: a file, and nothing beside it if that is all.
    readonly property bool filesLead: !App.hasHealth && !hasOffer
    readonly property bool hasRight: !filesLead || byHand || files.length > 0
    readonly property real between: 16

    widest: hasRight ? 1340 : 760

    component Other: ImportChoice {
        isNarrow: page.isNarrow
        title: page.files.length > 0 ? qsTr("Another CSV file") : qsTr("A CSV file")
        text: qsTr("One record a line, with a date. The first line names the columns. Most spreadsheets and apps can save one.")
        brief: qsTr("One record a line, with a date")
        button: qsTr("Choose a file")
        onClicked: dialog.open()
    }
    component Known: Repeater {
        model: page.files
        ImportChoice {
            required property var modelData
            isNarrow: page.isNarrow
            title: modelData.name
            text: qsTr("This project has %1. The newest is from %2.").arg(modelData.count).arg(modelData.newest)
                + " " + qsTr("The app can't check a file by itself, so choose a newer copy. Only what is new is added.")
            button: qsTr("Choose a newer file")
            onClicked: dialog.open()
        }
    }

    PageTop {
        isNarrow: page.isNarrow
        title: App.hasData ? qsTr("Import data") : qsTr("Bring in your data")
        back: App.hasData ? App.projectName : qsTr("Projects")
        backName: App.hasData ? qsTr("Back to the chart") : qsTr("Back to projects")
        note: App.hasData ? "" : page.isNarrow ? qsTr("1 of 3") : qsTr("Step 1 of 3")
        onBackClicked: App.hasData ? App.showChart() : App.showProjects()
    }
    Flow {
        id: sides
        width: parent.width
        spacing: page.between
        readonly property real most: page.filesLead ? (width - page.between) / 2 : (width - page.between) * 2 / 3
        Column {
            width: page.isNarrow || !page.hasRight ? sides.width : sides.most
            spacing: page.between
            HealthCard { visible: App.hasHealth }
            OfferedCard { visible: page.hasOffer }
            Loader {
                active: page.filesLead
                visible: active
                width: parent.width
                sourceComponent: page.files.length > 0 ? knownFiles : otherFile
            }
        }
        Column {
            visible: page.hasRight
            width: page.isNarrow ? sides.width : sides.width - sides.most - page.between
            spacing: page.isNarrow ? 0 : page.between
            Loader {
                active: !page.filesLead
                visible: active
                width: parent.width
                sourceComponent: knownFiles
            }
            Loader {
                active: !page.filesLead || page.files.length > 0
                visible: active
                width: parent.width
                sourceComponent: otherFile
            }
            ImportChoice {
                visible: page.byHand
                isNarrow: page.isNarrow
                title: qsTr("By hand")
                text: qsTr("One tap a day is enough, such as happy or not. You can bring in a file later.")
                brief: qsTr("One tap a day is enough")
                button: qsTr("Start logging")
                onClicked: App.showLog()
            }
        }
    }
    Words {
        visible: !App.hasHealth
        text: Qt.platform.os === "ios" ? qsTr("Apple Health is not available on this device.")
            : qsTr("Apple Health import is only available on iPhone and iPad.")
    }
    Words {
        quiet: true
        font.pixelSize: 15
        text: qsTr("The app does not send what you bring in anywhere.")
            + (App.hasData ? "" : " " + qsTr("Every record needs a date, and that is all."))
    }

    Component {
        id: otherFile
        Other {}
    }
    Component {
        id: knownFiles
        Column {
            spacing: page.isNarrow ? 0 : page.between
            Known {}
        }
    }
    FileDialog {
        id: dialog
        title: qsTr("Choose a CSV file")
        nameFilters: [qsTr("CSV and text files (*.csv *.tsv *.txt)"), qsTr("All files (*)")]
        onAccepted: App.importFile(selectedFile)
    }
}
