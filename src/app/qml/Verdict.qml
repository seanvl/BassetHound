// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// What the app makes of a comparison, in a word, a sentence and a few more.
Column {
    id: verdict

    property var answer: ({}) // verdict, sentence and more
    property bool isSmall: false

    spacing: isSmall ? 6 : 10

    Rectangle {
        visible: word.text !== ""
        width: word.width + 20
        height: word.height + 10
        radius: 8
        color: Theme.soft
        Words {
            id: word
            x: 10
            y: 5
            width: implicitWidth
            text: verdict.answer?.verdict ?? ""
            font { pixelSize: 14; weight: Font.Bold }
        }
    }
    Words {
        text: verdict.answer?.sentence ?? ""
        font { pixelSize: verdict.isSmall ? 21 : 26; weight: Font.ExtraBold }
        lineHeight: 1.05
    }
    Words {
        visible: text !== ""
        text: verdict.answer?.more ?? ""
        font.pixelSize: verdict.isSmall ? 15 : 16
    }
    Words {
        visible: text !== ""
        quiet: true
        text: verdict.answer?.rest ?? ""
        font.pixelSize: verdict.isSmall ? 15 : 16
    }
}
