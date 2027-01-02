// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Whether the measure goes with one of the layers: the answer, the averages behind it, and
// what else there is to see, next to each other where there is room.
Grid {
    id: panel

    property int days: 0
    property bool unfolded: false // for pictures of the app
    property string picked: App.layerList.featured // the layer to compare with
    signal addLayer()
    signal changeCity()

    readonly property real each: (width - (columns - 1) * columnSpacing) / columns
    readonly property var shown: App.layers
    readonly property var compared: shown.find(layer => layer.key === picked) ?? shown[0] ?? null
    // Naming what the answer depends on makes it follow every change.
    readonly property var answer: {
        App.measureName
        App.cityName
        const found = compared !== null ? App.layerAnswer(compared.key, days) : {}
        return found.verdict !== undefined ? found : null
    }
    readonly property var medication: answer?.medication ?? null
    readonly property var sections: (medication?.sections ?? []).concat(medication?.after?.sections ?? [])
    readonly property bool fromMiddle: answer?.fromMiddle ?? false
    // Bigger changes, such as a corrected mood scale, come without a new name.
    Connections {
        target: App
        function onMeasureChanged() { panel.answerChanged() }
    }

    columnSpacing: 40
    rowSpacing: 18

    Column {
        width: panel.each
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
            Repeater {
                model: panel.shown
                PushButton {
                    required property var modelData
                    width: Math.min(implicitWidth, panel.each)
                    leftPadding: 14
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

        Verdict {
            visible: panel.answer !== null
            width: parent.width
            answer: panel.answer
            isSmall: panel.columns === 1
        }
        Words {
            visible: panel.medication !== null
            quiet: true
            font.pixelSize: 14
            text: qsTr("Talk to your doctor or pharmacist about missed doses, and before you change a medication.")
        }
    }

    Column {
        visible: panel.answer !== null
        width: panel.each
        spacing: 14
        AnswerBars {
            visible: panel.sections.length > 0
            width: parent.width
            title: panel.sections[0]?.title ?? ""
            groups: panel.sections[0]?.groups ?? []
            note: panel.sections[0]?.note ?? ""
            fromMiddle: panel.fromMiddle
        }
        AnswerBars {
            visible: groups.length > 0
            width: parent.width
            title: panel.answer?.groupsTitle ?? ""
            groups: panel.answer?.groups ?? []
            note: panel.answer?.groupsNote ?? ""
            fromMiddle: panel.fromMiddle
        }
        Words {
            visible: panel.fromMiddle && panel.sections.length > 0
            quiet: true
            font.pixelSize: 14
            text: qsTr("The upright line is Neutral. Bars to the right are better.")
        }
        Words {
            visible: panel.medication !== null
            quiet: true
            font.pixelSize: 14
            text: [[panel.medication?.taken, qsTr("\u25cf %1 taken")], [panel.medication?.skipped, qsTr("\u00d7 %1 skipped")],
                [panel.medication?.unmarked, qsTr("\u25cb %1 without a record")]]
                .filter(one => one[0] > 0).map(one => one[1].arg(one[0])).join("   ")
        }
        DoseChoice {
            visible: panel.medication?.several ?? false
            width: parent.width
            name: panel.medication?.name ?? ""
            byDose: panel.medication?.byDose ?? false
            onChosen: byDose => App.setByDose(panel.compared.key, byDose)
        }
    }

    Column {
        visible: panel.compared !== null
        width: panel.each
        MedicationAnswer {
            visible: panel.medication !== null
            width: parent.width
            medication: panel.medication
            sections: panel.sections.slice(1)
            fromMiddle: panel.fromMiddle
            unfolded: panel.unfolded
            onUnmarkedChosen: index => App.setUnmarked(panel.compared.key, index)
            onHoursChosen: hours => App.setHoursAfterDose(panel.compared.key, hours)
            onMorningChosen: hour => App.setMorningUntil(panel.compared.key, hour)
        }
        Fold {
            visible: panel.answer !== null
            title: qsTr("How this was worked out")
            isOpen: panel.unfolded
            Words {
                quiet: true
                text: panel.answer?.how ?? ""
                font.pixelSize: 15
            }
        }
        Words {
            visible: text !== ""
            quiet: true
            topPadding: 8
            font.pixelSize: 14
            text: panel.answer?.credit ?? ""
        }
        PushButton {
            visible: panel.compared?.lookedUp ?? false
            look: "link"
            text: qsTr("Change city")
            onClicked: panel.changeCity()
        }
    }
}
