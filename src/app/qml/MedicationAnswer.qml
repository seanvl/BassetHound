// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What only the answer about a medication has: how many doses were taken and skipped, the
// measure at each dose, around skipped doses and in the hours after a dose, and what days without a record were.
Column {
    id: panel

    property var medication: ({}) // as in MedicationText
    property bool fromMiddle: false
    signal unmarkedChosen(int index)
    signal hoursChosen(int hours)
    signal morningChosen(int hour)

    readonly property var after: medication.after ?? ({}) // only for a mood with times
    readonly property bool hasAfter: after.sections !== undefined
    readonly property var sections: (medication.sections ?? []).concat(after.sections ?? [])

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
            Words {
                visible: text !== ""
                quiet: true
                font.pixelSize: 14
                topPadding: 4
                text: section.modelData.note ?? ""
            }
        }
    }
    Words {
        visible: panel.sections.length > 0 && panel.fromMiddle
        quiet: true
        font.pixelSize: 14
        text: qsTr("The upright line is Neutral. Bars to the right are better.")
    }

    // What counts as after a dose.
    Words {
        visible: panel.hasAfter && text !== ""
        quiet: true
        font.pixelSize: 14
        text: panel.after.leftOut ?? ""
    }
    Choice {
        visible: panel.hasAfter
        width: parent.width
        label: qsTr("A mood goes with the last dose for up to")
        options: panel.after.hours?.texts ?? []
        current: panel.after.hours?.current ?? -1
        onChosen: index => panel.hoursChosen(panel.after.hours.values[index])
    }
    Choice {
        visible: panel.hasAfter
        width: parent.width
        label: qsTr("Morning doses are those before")
        options: panel.after.morningUntil?.texts ?? []
        current: panel.after.morningUntil?.current ?? -1
        onChosen: index => panel.morningChosen(panel.after.morningUntil.values[index])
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
