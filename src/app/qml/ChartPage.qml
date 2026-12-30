// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Page {
    id: page

    readonly property bool empty: App.measureName === ""

    widest: 1180

    PushButton {
        look: "link"
        text: "\u2039 " + App.projectName
        Accessible.name: qsTr("Back to projects. This project is %1.").arg(App.projectName)
        width: Math.min(implicitWidth, parent.width)
        onClicked: App.showProjects()
    }
    Title { text: page.empty ? qsTr("Nothing to chart yet") : App.measureName }
    Words {
        visible: page.empty
        text: qsTr("The chart needs something measured, such as mood or any set of numbers. Import a file "
                 + "that has one, or change how your data is read.")
    }

    Row {
        id: ranges
        property int days: 182
        visible: !page.empty
        spacing: 6
        Repeater {
            model: [[7, qsTr("Week")], [30, qsTr("Month")], [182, page.width < 520 ? qsTr("6 mo.") : qsTr("6 months")],
                [365, qsTr("Year")], [0, qsTr("All")]]
            PushButton {
                required property var modelData
                text: modelData[1]
                chosen: ranges.days === modelData[0]
                leftPadding: page.width < 520 ? 9 : 16
                font.pixelSize: page.width < 520 ? 15 : 16
                onClicked: ranges.days = modelData[0]
            }
        }
    }
    Column {
        visible: !page.empty
        width: parent.width
        Words {
            text: chart.heading
            font { pixelSize: 20; weight: Font.Bold }
        }
        Words {
            quiet: true
            text: chart.detail
            font.pixelSize: 15
        }
    }
    MeasureChart {
        id: chart
        visible: !page.empty
        width: parent.width
        height: Math.max(290, Math.min(440, page.height - 390))
        source: App
        days: ranges.days
        focus: true
        activeFocusOnTab: true
        ink: Theme.ink
        muted: Theme.muted
        gridLine: Theme.line
        pleasant: Theme.up
        unpleasant: Theme.down
        Accessible.role: Accessible.Chart
        Accessible.name: App.measureName + ". " + chart.heading + ". " + chart.detail
    }
    Words {
        visible: !page.empty
        quiet: true
        text: chart.key
        font.pixelSize: 14
    }
    Flow {
        width: parent.width
        spacing: 10
        topPadding: 6
        PushButton {
            text: qsTr("Import a file")
            onClicked: App.showImport()
        }
        PushButton {
            text: qsTr("Your data")
            onClicked: App.editData()
        }
    }
}
