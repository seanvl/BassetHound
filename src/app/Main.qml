// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Window {
    id: window

    // Follows the system's light or dark setting. "--theme" can override it.
    property string theme: ""
    readonly property bool dark: theme === "" ? system.window.hslLightness < 0.5 : theme === "dark"

    readonly property color ink: dark ? "#f3f0f7" : "#1d1828"
    readonly property color muted: dark ? "#aaa3b5" : "#625c6e"
    readonly property real margin: Math.max(16, width * 0.025)

    width: 900
    height: 600
    visible: true
    title: qsTr("Basset Hound")
    color: dark ? "#16131c" : "#ffffff"

    SystemPalette { id: system }

    Flickable {
        id: page
        anchors.fill: parent
        contentHeight: content.height + 2 * window.margin
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: content
            x: window.margin
            y: window.margin
            width: page.width - 2 * window.margin

            Text {
                width: parent.width
                text: qsTr("My mood")
                color: window.ink
                font { pixelSize: 38; weight: Font.ExtraBold }
                wrapMode: Text.Wrap
                bottomPadding: 14
            }
            Text {
                width: parent.width
                text: chart.heading
                color: window.ink
                font { pixelSize: 20; weight: Font.Bold }
                wrapMode: Text.Wrap
            }
            Text {
                width: parent.width
                text: chart.detail
                color: window.muted
                font.pixelSize: 15
                wrapMode: Text.Wrap
                bottomPadding: 8
            }
            MoodChart {
                id: chart
                width: parent.width
                height: Math.max(290, Math.min(420, page.height - 220))
                focus: true
                ink: window.ink
                muted: window.muted
                gridLine: window.dark ? "#332e3c" : "#e6e3ea"
                pleasant: window.dark ? "#e76624" : "#f47230"
                unpleasant: window.dark ? "#338ced" : "#257de0"
                Accessible.role: Accessible.Chart
                Accessible.name: chart.heading + ". " + chart.detail
            }
            Text {
                width: parent.width
                text: qsTr("Each dot is a day. The line is the 7-day average.")
                color: window.muted
                font.pixelSize: 14
                wrapMode: Text.Wrap
                topPadding: 6
            }
            Text {
                width: parent.width
                text: qsTr("Test chart, made-up data")
                color: window.muted
                font.pixelSize: 14
                wrapMode: Text.Wrap
                topPadding: 18
            }
        }
    }
}
