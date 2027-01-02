// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Changes everything that is ticked in the list together. Nothing happens before the button for it.
Column {
    id: several

    property bool isSmall: false // for a phone, below the list
    readonly property var ticked: App.dataList.ticked
    readonly property int count: ticked.count ?? 0
    readonly property int doses: ticked.doses ?? 0
    readonly property int measures: ticked.measures ?? 0
    readonly property var ways: ticked.combines ?? []
    readonly property var wayNames: [qsTr("Their average"), qsTr("Their total"), qsTr("The first"), qsTr("The last"),
        qsTr("The highest"), qsTr("The lowest")]
    // What to change: nothing until the user chose.
    property var byDose: null
    property int combine: -1
    readonly property var change: {
        const wanted = {}
        if (byDose !== null && doses > 0)
            wanted.byDose = byDose
        if (ways.includes(combine))
            wanted.combine = combine
        return wanted
    }
    readonly property int changes: (change.byDose !== undefined ? doses : 0) + (change.combine !== undefined ? measures : 0)

    spacing: isSmall ? 10 : 16

    function startOver() {
        byDose = null
        combine = -1
    }
    onCountChanged: if (count === 0) startOver()

    Words {
        text: several.count === 0 ? qsTr("Tick what you want to change") : qsTr("Change %1 together").arg(several.count)
        font { pixelSize: several.isSmall ? 20 : 24; weight: Font.ExtraBold }
        lineHeight: 1.1
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    Words {
        visible: !several.isSmall && several.count > 0
        quiet: true
        text: several.ticked.names ?? ""
    }
    Item {
        visible: App.severalDone !== ""
        width: parent.width
        height: 44
        Words {
            anchors { left: parent.left; right: undo.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            text: App.severalDone
            font.weight: Font.DemiBold
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        PushButton {
            id: undo
            anchors.right: parent.right
            height: 44
            text: qsTr("Undo")
            onClicked: App.undoSeveral()
        }
    }
    Column {
        visible: several.doses > 0
        width: parent.width
        spacing: 4
        Words {
            quiet: true
            font.pixelSize: 14
            text: several.doses === several.count ? qsTr("Show them")
                : several.doses === 1 ? qsTr("Show the one that has more than one dose")
                : qsTr("Show the %1 that have more than one dose").arg(several.doses)
        }
        Segments {
            readonly property bool isTight: several.width < 420
            size: isTight ? 15 : 16
            side: several.width < 320 ? 7 : isTight ? 11 : 14
            options: [{key: null, text: isTight ? qsTr("As is") : qsTr("Leave as is")},
                {key: false, text: isTight ? qsTr("Together") : qsTr("Keep together")},
                {key: true, text: isTight ? qsTr("By dose") : qsTr("Separate by dose")}]
            current: several.byDose
            onChosen: byDose => several.byDose = byDose
        }
    }
    Choice {
        visible: several.ways.length > 0
        width: several.width < 560 ? several.width : several.width / 2
        label: several.measures === several.count ? qsTr("Several on one day become")
            : several.measures === 1 ? qsTr("For the one measure, several on one day become")
            : qsTr("For the %1 measures, several on one day become").arg(several.measures)
        options: [qsTr("Leave as is")].concat(several.ways.map(way => several.wayNames[way]))
        current: several.ways.indexOf(several.combine) + 1
        onChosen: index => several.combine = index === 0 ? -1 : several.ways[index - 1]
    }
    Words {
        visible: several.count > 0 && several.doses === 0 && several.ways.length === 0
        quiet: true
        text: qsTr("There is no setting that these share. You can take them out of this project.")
    }
    Flow {
        visible: several.count > 0
        width: parent.width
        spacing: 10
        PushButton {
            visible: several.doses > 0 || several.ways.length > 0
            enabled: several.changes > 0
            look: "main"
            height: 46
            font.pixelSize: 16
            text: several.changes > 0 ? qsTr("Change %1").arg(several.changes) : qsTr("Change")
            onClicked: if (App.changeSeveral(several.change)) several.startOver()
        }
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            text: several.isSmall ? qsTr("Take out") : qsTr("Take them out of this project")
            Accessible.name: qsTr("Take %1 out of this project").arg(several.count)
            onClicked: remove.open()
        }
    }
    Words {
        visible: !several.isSmall
        quiet: true
        font.pixelSize: 14
        text: qsTr("Your records stay as they are. You can undo a change right after.")
    }

    AskDialog {
        id: remove
        heading: several.count === 1 ? qsTr("Take it out of this project?") : qsTr("Take %1 out of this project?").arg(several.count)
        body: (several.ticked.names ?? "") + "\n\n" + qsTr("Nothing is deleted. They stay in My data, and you can use them again with Import data.")
        action: qsTr("Take out")
        refusal: several.count === 1 ? qsTr("Keep it") : qsTr("Keep them")
        onAgreed: App.takeOutSeveral()
    }
}
