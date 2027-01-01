// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// How to make a recipe. The same text is in the Recipes folder.
Column {
    spacing: 14
    Repeater {
        model: App.recipes.guide
        Column {
            id: part
            required property int index
            required property var modelData
            width: parent.width
            spacing: 6
            Words {
                visible: part.index > 0 // the first one is the title of the page
                text: part.modelData.title
                font { pixelSize: 21; weight: Font.ExtraBold }
            }
            Words { text: part.modelData.text }
        }
    }
}
