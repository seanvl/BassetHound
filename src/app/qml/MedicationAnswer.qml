// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// More about a medication than whether it was taken: each part opens on its own. The app
// shows what goes together and never suggests a dose.
Column {
    id: panel

    property var medication: ({}) // as in MedicationText
    property var sections: [] // the parts that aren't shown elsewhere
    property bool fromMiddle: false
    property bool unfolded: false
    signal unmarkedChosen(int index)
    signal hoursChosen(int hours)
    signal morningChosen(int hour)

    readonly property var after: medication?.after ?? ({}) // only for a mood with times
    readonly property bool hasAfter: after.sections !== undefined

    Repeater {
        model: panel.sections
        Fold {
            id: section
            required property var modelData
            title: modelData.title
            isOpen: panel.unfolded
            AnswerBars {
                width: parent.width
                groups: section.modelData.groups
                note: section.modelData.note ?? ""
                fromMiddle: panel.fromMiddle
            }
        }
    }
    Fold {
        visible: panel.hasAfter
        title: qsTr("What counts as after a dose")
        isOpen: panel.unfolded
        Words {
            visible: text !== ""
            quiet: true
            font.pixelSize: 14
            text: panel.after.leftOut ?? ""
        }
        Choice {
            width: parent.width
            label: qsTr("A mood goes with the last dose for up to")
            options: panel.after.hours?.texts ?? []
            current: panel.after.hours?.current ?? -1
            onChosen: index => panel.hoursChosen(panel.after.hours.values[index])
        }
        Choice {
            width: parent.width
            label: qsTr("Morning doses are those before")
            options: panel.after.morningUntil?.texts ?? []
            current: panel.after.morningUntil?.current ?? -1
            onChosen: index => panel.morningChosen(panel.after.morningUntil.values[index])
        }
    }
    Fold {
        visible: (panel.medication?.unmarked ?? 0) > 0 || (panel.medication?.unmarkedAs ?? 0) !== 0
        title: qsTr("Days without a record")
        isOpen: panel.unfolded
        Choice {
            width: parent.width
            label: qsTr("What were the days without a record?")
            options: [qsTr("I don't know"), qsTr("Taken"), qsTr("Skipped")]
            current: panel.medication?.unmarkedAs ?? 0
            onChosen: index => panel.unmarkedChosen(index)
        }
    }
}
