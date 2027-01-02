// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// How to read the chart, for who wants to know.
Sheet {
    id: help

    property string about // what the chart says about itself
    property bool isNarrow: false // where the rules are below the groups

    Words {
        text: qsTr("How to read this chart")
        font { pixelSize: 24; weight: Font.ExtraBold }
        Accessible.role: Accessible.Heading
    }
    Words {
        visible: text !== ""
        text: App.asYesNo ? App.yesNo.note : help.about
    }
    Words {
        visible: !App.asYesNo
        text: qsTr("Touch the chart to see a day.")
    }
    Words {
        visible: App.asYesNo
        text: (App.yesNo.grouped ? qsTr("Tap a group to see its days.")
                                 : qsTr("Tap a day to see what was recorded. A triangle marks a day unlike its group.")) + " "
              + (help.isNarrow ? qsTr("Further down, you can change what counts as good, taken and more.")
                               : qsTr("Tap the rule next to a row to change what counts as yes."))
    }
    Words {
        visible: !App.asYesNo && !App.asGroups
        text: qsTr("Compact takes the height from levels of mood that no day here reached. Those get stripes and a broken edge, "
                 + "and the others keep their height. Full scale shows all seven the same size.")
    }
    PushButton {
        width: parent.width
        text: qsTr("Close")
        focus: true
        onClicked: help.close()
    }
}
