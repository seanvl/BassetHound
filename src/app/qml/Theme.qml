// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

pragma Singleton
import QtQuick

QtObject {
    property bool dark: false

    readonly property color back: dark ? "#16131c" : "#ffffff"
    readonly property color ink: dark ? "#f3f0f7" : "#1d1828"
    readonly property color muted: dark ? "#aaa3b5" : "#625c6e"
    readonly property color line: dark ? "#332e3c" : "#e6e3ea"
    readonly property color soft: dark ? "#231f2b" : "#f4f2f6"
    readonly property color up: dark ? "#e76624" : "#f47230"
    readonly property color down: dark ? "#338ced" : "#257de0"
    readonly property color layer: dark ? "#00a888" : "#00a083"
    readonly property color layerNo: dark ? "#7d6a00" : "#9a6b00" // where a layer is a no
    readonly property color off: dark ? "#5b5468" : "#c9c4d1" // a switch that is off
    readonly property color upText: "#1d1005"
    readonly property color error: dark ? "#ff9d94" : "#b3261e"
    readonly property color focus: dark ? "#9887ef" : "#6a4ce2"
    // The panel that says when things happened.
    readonly property color dateFill: dark ? "#2a2440" : "#efebfd"
    readonly property color dateLine: dark ? "#9887ef" : "#6a4ce2"

    // Of a mood from 0, the lowest, to 6: from blue over gray to orange, as on the chart.
    function levelColor(level) {
        const from = level < 3 ? down : up
        const part = Math.abs(level - 3) / 3
        return Qt.rgba(off.r + (from.r - off.r) * part, off.g + (from.g - off.g) * part, off.b + (from.b - off.b) * part, 1)
    }
}
