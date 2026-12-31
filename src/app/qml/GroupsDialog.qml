// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Puts the seven levels of mood into groups of the user's own.
Sheet {
    id: dialog

    Words {
        text: qsTr("Group my moods")
        font { pixelSize: 24; weight: Font.ExtraBold }
    }
    Words {
        quiet: true
        text: qsTr("Split or join the levels, and give each group a name of your own. Your records stay as they are.")
    }
    Repeater {
        model: App.groups.groups
        Column {
            id: group
            required property int index
            required property var modelData
            width: parent.width
            spacing: 14
            Rectangle {
                width: parent.width
                height: inside.height + 28
                radius: 16
                color: Theme.back
                border { width: 1.5; color: Theme.line }
                Column {
                    id: inside
                    x: 14
                    y: 14
                    width: parent.width - 28
                    spacing: 6
                    Field {
                        width: parent.width
                        label: qsTr("Name")
                        placeholder: qsTr("Such as Good days")
                        input.maximumLength: 24
                        error: App.groups.wrong === group.index ? App.groups.error : ""
                        onEdited: text => App.groups.rename(group.index, text)
                        Component.onCompleted: text = group.modelData.name
                    }
                    Repeater {
                        model: group.modelData.levels
                        Column {
                            id: level
                            required property var modelData
                            width: parent.width
                            Item {
                                width: parent.width
                                height: 36
                                Rectangle {
                                    id: dot
                                    width: 12
                                    height: 12
                                    radius: 6
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: level.modelData.level > 0 ? Theme.up : level.modelData.level < 0 ? Theme.down : Theme.muted
                                }
                                Words {
                                    x: 24
                                    width: parent.width - x - days.width - 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: level.modelData.name
                                }
                                Words {
                                    id: days
                                    width: implicitWidth
                                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                    quiet: true
                                    font.pixelSize: 14
                                    text: level.modelData.days
                                }
                            }
                            GroupCut {
                                visible: level.modelData.canSplit
                                x: 10
                                Accessible.name: qsTr("Split below %1").arg(level.modelData.name)
                                onClicked: App.groups.split(group.index, level.modelData.level)
                            }
                        }
                    }
                }
            }
            GroupCut {
                visible: group.modelData.canJoin
                joins: true
                anchors.horizontalCenter: parent.horizontalCenter
                onClicked: App.groups.join(group.index)
            }
        }
    }
    ErrorText { text: App.groups.error }
    PushButton {
        look: "main"
        width: parent.width
        text: qsTr("Use these groups")
        onClicked: {
            if (App.groups.save())
                dialog.close()
        }
    }
    PushButton {
        width: parent.width
        text: qsTr("Cancel")
        onClicked: dialog.close()
    }
    PushButton {
        look: "link"
        text: qsTr("Start over with the suggested groups")
        onClicked: App.groups.startOver()
    }
}
