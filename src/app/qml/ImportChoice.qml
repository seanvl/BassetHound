// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// One way to bring something in: a card with a button, or only a row on a narrow screen.
Loader {
    id: choice

    property bool isNarrow: false
    property string title
    property string text
    property string brief: text // for the row
    property string button

    signal clicked

    width: parent ? parent.width : 0
    sourceComponent: isNarrow ? row : card

    Component {
        id: card
        Card {
            Words {
                text: choice.title
                font { pixelSize: 20; weight: Font.Bold }
            }
            Words {
                quiet: true
                text: choice.text
            }
            PushButton {
                width: parent.width
                text: choice.button
                onClicked: choice.clicked()
            }
        }
    }
    Component {
        id: row
        AbstractButton {
            id: tap
            implicitHeight: words.height + 24
            Accessible.name: choice.title + ". " + choice.button
            Accessible.description: choice.brief
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            onClicked: choice.clicked()
            background: Rectangle {
                color: tap.hovered || tap.down ? Theme.soft : Theme.back
                border { width: tap.visualFocus ? 3 : 0; color: Theme.focus }
                Rectangle { width: parent.width; height: 1; color: Theme.line }
            }
            contentItem: Item {
                Column {
                    id: words
                    anchors { left: parent.left; right: arrow.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                    spacing: 2
                    Words {
                        text: choice.title
                        font { pixelSize: 18; weight: Font.Bold }
                    }
                    Words {
                        quiet: true
                        text: choice.brief
                        font.pixelSize: 15
                    }
                }
                Chevron {
                    id: arrow
                    anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                }
            }
        }
    }
}
