// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// The plain answer first, then what is behind it.
Column {
    id: panel

    property int days: 0
    property bool explained: false
    property string picked: App.layerList.featured // the layer to compare with
    signal addLayer()
    signal changeCity()

    readonly property var shown: App.layers
    readonly property var compared: shown.find(layer => layer.key === picked) ?? shown[0] ?? null
    // Naming what the answer depends on makes it follow every change.
    readonly property var answer: {
        App.measureName
        App.cityName
        const found = compared !== null ? App.layerAnswer(compared.key, days) : {}
        return found.verdict !== undefined ? found : null
    }
    // Bigger changes, such as a corrected mood scale, come without a new name.
    Connections {
        target: App
        function onMeasureChanged() { panel.answerChanged() }
    }

    spacing: 10

    Column {
        visible: panel.compared === null
        width: parent.width
        spacing: 10
        Words {
            text: qsTr("What goes with %1?").arg(App.measureName)
            font { pixelSize: 26; weight: Font.ExtraBold }
        }
        Words {
            quiet: true
            text: qsTr("Switch on anything in your project. The answer shows up here.")
        }
        PushButton {
            look: "main"
            text: qsTr("Choose what to add")
            onClicked: panel.addLayer()
        }
    }

    // Which layer the answer is about, when there are several.
    Flow {
        visible: panel.shown.length > 1
        width: parent.width
        spacing: 8
        bottomPadding: 6
        Repeater {
            model: panel.shown
            PushButton {
                required property var modelData
                text: modelData.name
                chosen: panel.compared !== null && panel.compared.key === modelData.key
                Accessible.name: qsTr("Compare with %1").arg(modelData.name)
                onClicked: panel.picked = modelData.key
            }
        }
    }

    // How the lookup is going. Saved weather stays in use meanwhile.
    Column {
        visible: panel.compared !== null && panel.compared.weather
                 && (App.weatherLoading || App.weatherError !== "" || panel.answer === null)
        width: parent.width
        spacing: 10
        Words {
            text: App.weatherLoading ? qsTr("Getting the weather from NASA\u2026")
                : App.weatherError === "" ? qsTr("There is no weather for these dates yet")
                : panel.answer === null ? qsTr("The weather could not be looked up")
                                        : qsTr("The newest weather could not be looked up")
            font { pixelSize: panel.answer === null ? 24 : 16; weight: Font.Bold }
        }
        Words {
            quiet: true
            text: App.weatherLoading ? qsTr("This usually takes a few seconds.")
                : App.weatherError !== "" ? App.weatherError + " " + qsTr("Your records are saved and have not changed.")
                : panel.compared?.delay ?? ""
        }
        PushButton {
            visible: App.weatherError !== ""
            text: qsTr("Try again")
            onClicked: App.lookUpWeather()
        }
    }

    Column {
        visible: panel.answer !== null
        width: parent.width
        spacing: 10

        Rectangle {
            width: verdict.width + 20
            height: verdict.height + 10
            radius: 8
            color: Theme.soft
            Words {
                id: verdict
                x: 10
                y: 5
                width: implicitWidth
                text: panel.answer?.verdict ?? ""
                font { pixelSize: 14; weight: Font.Bold }
            }
        }
        Words {
            text: panel.answer?.sentence ?? ""
            font { pixelSize: 28; weight: Font.ExtraBold }
            lineHeight: 1.05
        }
        Words { text: panel.answer?.more ?? "" }

        Words {
            visible: (panel.answer?.groups ?? []).length > 0
            text: panel.answer?.groupsTitle ?? ""
            font { pixelSize: 17; weight: Font.Bold }
            topPadding: 10
        }
        Repeater {
            model: panel.answer?.groups ?? []
            Item {
                id: row
                required property var modelData
                readonly property bool fromMiddle: panel.answer?.fromMiddle ?? false
                width: panel.width
                height: Math.max(label.height, value.height) + 6
                Accessible.role: Accessible.StaticText
                Accessible.name: modelData.name + ", " + modelData.days + ": " + modelData.value

                Column {
                    id: label
                    width: 112
                    anchors.verticalCenter: parent.verticalCenter
                    Words { text: row.modelData.name; font.pixelSize: 15; maximumLineCount: 2; elide: Text.ElideRight }
                    Words { text: row.modelData.days; quiet: true; font.pixelSize: 13 }
                }
                Item {
                    id: track
                    x: 120
                    width: row.width - 120 - 104
                    height: parent.height
                    readonly property real start: row.fromMiddle ? width / 2 : 0
                    readonly property real size: Math.abs(row.modelData.share) * (row.fromMiddle ? width / 2 : width)
                    Rectangle {
                        x: row.modelData.share < 0 ? track.start - width : track.start
                        width: track.size
                        height: 18
                        radius: 4
                        anchors.verticalCenter: parent.verticalCenter
                        color: row.modelData.share < 0 ? Theme.down : Theme.up
                    }
                    Rectangle {
                        x: track.start
                        width: 1
                        height: parent.height
                        color: Theme.muted
                    }
                }
                Words {
                    id: value
                    x: row.width - 96
                    width: 96
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.value
                    font { pixelSize: 14; weight: Font.DemiBold }
                }
            }
        }
        Words {
            visible: (panel.answer?.groups ?? []).length > 0 && (panel.answer?.fromMiddle ?? false)
            quiet: true
            font.pixelSize: 14
            text: qsTr("The upright line is Neutral. Bars to the right are better.")
        }

        Words {
            visible: text !== ""
            quiet: true
            font.pixelSize: 14
            text: panel.answer?.credit ?? ""
        }
        PushButton {
            look: "link"
            text: panel.explained ? qsTr("Hide how this was worked out") : qsTr("How this was worked out")
            onClicked: panel.explained = !panel.explained
        }
        Words {
            visible: panel.explained
            quiet: true
            text: panel.answer?.how ?? ""
            font.pixelSize: 15
        }
    }

    Flow {
        visible: panel.compared !== null
        width: parent.width
        spacing: 10
        topPadding: 6
        PushButton {
            visible: App.layerList.offCount > 0
            text: qsTr("Add a layer")
            onClicked: panel.addLayer()
        }
        PushButton {
            text: qsTr("Remove %1").arg(panel.compared?.lookedUp ? panel.compared.name.toLowerCase() : panel.compared?.name ?? "")
            width: Math.min(implicitWidth, parent.width)
            onClicked: App.removeLayer(panel.compared.key)
        }
        PushButton {
            visible: panel.compared?.lookedUp ?? false
            text: qsTr("Change city")
            onClicked: panel.changeCity()
        }
    }
}
