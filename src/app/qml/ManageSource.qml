// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Where some of the data came from, with what there is to do about it.
Rectangle {
    id: source

    required property var modelData
    signal leaving(var go) // calls it once it is safe to leave the screen

    height: Math.max(58, words.height + 20)
    radius: 14
    color: Theme.soft

    Column {
        id: words
        anchors { left: parent.left; leftMargin: 16; right: buttons.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        Words {
            text: qsTr("%1: %2").arg(source.modelData.name).arg(source.modelData.count)
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            font.weight: Font.Bold
        }
        Words {
            visible: source.modelData.newest !== ""
            quiet: true
            text: source.width < 360 ? source.modelData.newest : qsTr("Newest: %1").arg(source.modelData.newest)
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            font.pixelSize: 14
        }
    }
    Row {
        id: buttons
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        PushButton {
            visible: source.modelData.isHealth && App.hasHealth
            enabled: !App.healthLoading
            height: 44
            leftPadding: 12
            text: App.healthLoading ? qsTr("Reading") : source.width < 420 ? qsTr("Check") : qsTr("Check for new")
            Accessible.name: qsTr("Check for new data")
            onClicked: source.leaving(() => App.checkHealth())
        }
        PushButton {
            look: "link"
            underlined: false
            ink: Theme.ink
            width: 44
            height: 44
            leftPadding: 4
            text: "\u2022\u2022\u2022"
            Accessible.name: qsTr("More about %1").arg(source.modelData.name)
            onClicked: more.open()
        }
    }

    Sheet {
        id: more
        Words {
            text: source.modelData.name
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        HealthSaving {
            visible: source.modelData.savable
            width: parent.width
        }
        Tick {
            text: source.modelData.savable ? qsTr("Remind me when an entry I add stays in this app")
                                           : qsTr("Remind me that entries I add stay in this app")
            checked: source.modelData.reminds
            onToggled: App.log.setReminds(source.modelData.name, checked)
        }
        PushButton {
            visible: App.recipes.isFor(source.modelData.name)
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("How this project reads it: %1").arg(App.recipes.current.name)
            onClicked: source.leaving(() => App.showRecipes())
        }
        PushButton {
            look: "main"
            width: parent.width
            text: qsTr("Done")
            onClicked: more.close()
        }
    }
}
