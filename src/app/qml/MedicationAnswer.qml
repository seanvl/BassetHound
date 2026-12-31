// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What only the answer about a medication has: how many doses were taken and skipped, the
// measure at each dose and around skipped doses, and what days without a record were.
Column {
    id: panel

    property var medication: ({}) // as in MedicationText
    property bool fromMiddle: false
    signal unmarkedChosen(int index)

    readonly property var sections: medication.sections ?? []

    spacing: 10

    Flow {
        width: parent.width
        spacing: 8
        Repeater {
            model: [{sign: "\u25cf", count: panel.medication.taken ?? 0, name: qsTr("taken")},
                {sign: "\u00d7", count: panel.medication.skipped ?? 0, name: qsTr("skipped")},
                {sign: "\u25cb", count: panel.medication.unmarked ?? 0, name: qsTr("no record")}]
            Rectangle {
                id: tally
                required property var modelData
                visible: modelData.count > 0
                width: tallyText.width + 20
                height: tallyText.height + 12
                radius: 8
                color: "transparent"
                border { width: 1; color: Theme.line }
                Words {
                    id: tallyText
                    x: 10
                    y: 6
                    width: implicitWidth
                    text: tally.modelData.sign + "  " + tally.modelData.count + " " + tally.modelData.name
                    font { pixelSize: 15; weight: Font.DemiBold }
                }
            }
        }
    }

    Repeater {
        model: panel.sections
        Column {
            id: section
            required property var modelData
            width: panel.width
            Words {
                text: section.modelData.title
                font { pixelSize: 17; weight: Font.Bold }
                topPadding: 10
                bottomPadding: 4
            }
            Repeater {
                model: section.modelData.groups
                GroupBar { fromMiddle: panel.fromMiddle }
            }
        }
    }
    Words {
        visible: panel.sections.length > 0 && panel.fromMiddle
        quiet: true
        font.pixelSize: 14
        text: qsTr("The upright line is Neutral. Bars to the right are better.")
    }

    Choice {
        visible: (panel.medication.unmarked ?? 0) > 0 || (panel.medication.unmarkedAs ?? 0) !== 0
        width: parent.width
        label: qsTr("What were the days without a record?")
        options: [qsTr("I don't know"), qsTr("Taken"), qsTr("Skipped")]
        current: panel.medication.unmarkedAs ?? 0
        onChosen: index => panel.unmarkedChosen(index)
    }
    Words {
        quiet: true
        font.pixelSize: 14
        text: qsTr("Talk to your doctor or pharmacist about missed doses, and before you change a medication.")
    }
}
