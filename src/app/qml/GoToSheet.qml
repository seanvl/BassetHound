// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Controls.Basic
import BassetHound

// Jumps to a month in a long list of entries. Each one says how many entries it has.
Sheet {
    id: sheet

    signal chosen(int year, int month)

    property var years: [] // as in EntryList, while this is open
    property int year: 0
    readonly property int decade: Math.floor(year / 10) * 10
    readonly property var decades: [...new Set(years.map(one => Math.floor(one.year / 10) * 10))]
    readonly property var shownYears: App.entryList.hasDecades ? years.filter(one => Math.floor(one.year / 10) * 10 === decade) : years
    readonly property var months: years.find(one => one.year === year)?.months ?? []

    // The newest one in that decade that has entries.
    function pickDecade(decade) {
        const some = years.filter(one => Math.floor(one.year / 10) * 10 === decade && one.count > 0)
        if (some.length > 0)
            year = some[some.length - 1].year
    }

    onAboutToShow: {
        years = App.entryList.years
        if (!years.some(one => one.year === year && one.count > 0))
            year = years.length > 0 ? years[years.length - 1].year : 0
    }

    component Part: AbstractButton {
        id: part
        property int count
        property bool chosen: false
        height: 54
        enabled: count > 0
        opacity: enabled ? 1 : 0.45
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("%1, %2 entries").arg(text).arg(count)
        Accessible.onPressAction: clicked()
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        background: Rectangle {
            radius: 12
            color: part.chosen ? Theme.ink : part.hovered || part.pressed ? Theme.line : Theme.soft
            border { width: part.visualFocus ? 3 : 0; color: Theme.focus }
        }
        contentItem: Item {
            Column {
                anchors.centerIn: parent
                width: parent.width
                Words {
                    text: part.text
                    color: part.chosen ? Theme.back : Theme.ink
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.NoWrap
                    lineHeight: 1
                    font.weight: Font.DemiBold
                }
                Words {
                    text: part.count.toLocaleString(Qt.locale(), "f", 0)
                    color: part.chosen ? Theme.back : Theme.muted
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.NoWrap
                    lineHeight: 1
                    font.pixelSize: 13
                }
            }
        }
    }
    component Heading: Words {
        quiet: true
        font.pixelSize: 15
    }

    Item {
        width: parent.width
        height: 44
        Words {
            anchors { left: parent.left; right: cancel.left; verticalCenter: parent.verticalCenter }
            text: qsTr("Go to")
            font { pixelSize: 24; weight: Font.ExtraBold }
        }
        PushButton {
            id: cancel
            anchors.right: parent.right
            height: 44
            text: qsTr("Cancel")
            onClicked: sheet.close()
        }
    }
    Heading {
        visible: App.entryList.hasDecades
        text: qsTr("Decade")
    }
    Flow {
        visible: App.entryList.hasDecades
        width: parent.width
        spacing: 6
        Repeater {
            model: sheet.decades
            PushButton {
                required property int modelData
                height: 44
                leftPadding: 12
                text: qsTr("%1s").arg(modelData)
                enabled: sheet.years.some(one => Math.floor(one.year / 10) * 10 === modelData && one.count > 0)
                opacity: enabled ? 1 : 0.45
                chosen: sheet.decade === modelData
                onClicked: sheet.pickDecade(modelData)
            }
        }
    }
    Heading {
        visible: sheet.years.length > 1
        text: qsTr("Year")
    }
    Grid {
        id: yearGrid
        visible: sheet.years.length > 1
        width: parent.width
        columns: 5
        spacing: 6
        Repeater {
            model: sheet.shownYears
            Part {
                required property var modelData
                width: (yearGrid.width - 4 * yearGrid.spacing) / 5
                text: modelData.year
                count: modelData.count
                chosen: sheet.year === modelData.year
                onClicked: sheet.year = modelData.year
            }
        }
    }
    Heading { text: qsTr("Month in %1").arg(sheet.year) }
    Grid {
        id: monthGrid
        width: parent.width
        columns: 4
        spacing: 6
        Repeater {
            model: sheet.months
            Part {
                required property int index
                required property var modelData
                width: (monthGrid.width - 3 * monthGrid.spacing) / 4
                text: Qt.locale().standaloneMonthName(index, Locale.ShortFormat)
                count: modelData
                onClicked: {
                    sheet.close()
                    sheet.chosen(sheet.year, index + 1)
                }
            }
        }
    }
}
