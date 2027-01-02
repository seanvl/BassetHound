// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
import QtQuick
import BassetHound

// A PickList in sight, with a search when it is long.
Column {
    id: box

    required property PickList list
    property bool isOneOf: false

    signal picked(string key)

    Search {
        visible: box.list.total > 8
        width: parent.width
        placeholderText: qsTr("Find one of %1").arg(box.list.total)
        text: box.list.search
        onTextEdited: box.list.search = text
    }
    Words {
        visible: box.list.search !== "" && box.list.found === 0
        quiet: true
        topPadding: 10
        text: qsTr("Nothing here has that in its name.")
    }
    Repeater {
        model: box.list
        ManageRow {
            required property var model
            width: box.width
            text: model.name
            count: model.count
            level: model.level
            group: model.group
            fold: model.fold
            isMore: model.isMore
            ticks: true
            isOneOf: box.isOneOf
            isTicked: model.isTicked
            onClicked: model.group !== "" ? box.list.toggle(model.group) : box.picked(model.key)
        }
    }
}
