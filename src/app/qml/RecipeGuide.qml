// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// How to make a recipe, with what each setting can say. The words are in RecipesModel, as the
// settings come from the app itself.
Flow {
    id: guide

    property int columns: 1
    readonly property var parts: App.recipes.guide
    // The list of every setting is about as long as the rest.
    readonly property int split: columns > 1 ? parts.length - 1 : parts.length

    spacing: 40

    component Part: Column {
        id: part
        required property int index
        required property var modelData
        property bool isFirst: false
        width: parent.width
        spacing: 6
        Words {
            visible: !part.isFirst // that one is the title of the page
            text: part.modelData.title
            font { pixelSize: 18; weight: Font.Bold }
        }
        Words { text: part.modelData.text }
    }
    Column {
        width: guide.columns > 1 ? (guide.width - guide.spacing) / 2 : guide.width
        spacing: 14
        Repeater {
            model: guide.parts.slice(0, guide.split)
            Part { isFirst: index === 0 }
        }
    }
    Column {
        visible: guide.columns > 1
        width: (guide.width - guide.spacing) / 2
        Repeater {
            model: guide.parts.slice(guide.split)
            Part {}
        }
    }
}
