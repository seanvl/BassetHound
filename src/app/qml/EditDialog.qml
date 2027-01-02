// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

// Makes a project or a folder, or changes one.
Sheet {
    id: dialog
    title: dialog.itemId === "" ? (dialog.isFolder ? qsTr("New folder") : qsTr("New project"))
                                   : (dialog.isFolder ? qsTr("Edit folder") : qsTr("Edit project"))

    property string itemId: "" // nothing for a new one
    property bool isFolder: false
    property var places: []
    property int place: 0
    signal removing()

    function openFor(item, folder) {
        itemId = item ? item.itemId : ""
        isFolder = folder
        name.text = item ? item.name : ""
        name.error = ""
        description.text = item && !folder ? item.description : ""
        favorite.on = item && !folder ? item.favorite : false
        problem.text = ""
        places = App.list.places(itemId)
        place = Math.max(0, places.findIndex(place => place.here))
        open()
    }
    function save() {
        const where = places[place].id
        if (isFolder) {
            name.error = itemId === "" ? App.list.createFolder(name.text, where)
                                       : App.list.editFolder(itemId, name.text, where)
            if (name.error === "")
                close()
            return
        }
        if (itemId === "") {
            name.error = App.createProject(name.text, where, description.text)
            if (name.error === "")
                close()
            return
        }
        name.error = App.editProject(itemId, name.text, description.text)
        if (name.error !== "")
            return
        problem.text = App.list.moveProject(itemId, where)
        if (problem.text !== "")
            return
        App.setFavorite(itemId, favorite.on)
        close()
    }

    onOpened: {
        // On a phone this brings up the keyboard, which hides the rest.
        if (itemId === "" || (Qt.platform.os !== "ios" && Qt.platform.os !== "android"))
            name.input.forceActiveFocus()
    }

    Field {
        id: name
        width: parent.width
        label: qsTr("Name")
        placeholder: dialog.isFolder ? qsTr("Such as Health") : qsTr("Such as My mood")
        onEdited: error = ""
        onAccepted: dialog.save()
    }
    LongField {
        id: description
        visible: !dialog.isFolder
        width: parent.width
        label: qsTr("Description, if you like")
        placeholder: qsTr("What this project is about, or what you hope to find out")
    }
    Choice {
        visible: dialog.places.length > 1
        width: parent.width
        label: dialog.isFolder ? qsTr("Inside") : qsTr("Folder")
        options: dialog.places.map(place => place.path)
        current: dialog.place
        onChosen: index => {
            dialog.place = index
            name.error = ""
        }
    }
    PushButton {
        id: favorite
        property bool on: false
        visible: !dialog.isFolder && dialog.itemId !== ""
        text: on ? qsTr("\u2605 Favorite") : qsTr("\u2606 Add to favorites")
        Accessible.checkable: true
        Accessible.checked: on
        onClicked: on = !on
    }
    ErrorText { id: problem }

    footer: [
        PushButton {
            look: "main"
            height: 46
            font.pixelSize: 16
            width: Math.min(implicitWidth, parent.width)
            text: dialog.itemId !== "" ? qsTr("Save") : dialog.isFolder ? qsTr("Create folder") : qsTr("Create project")
            onClicked: dialog.save()
        },
        PushButton {
            text: qsTr("Cancel")
            width: Math.min(implicitWidth, parent.width)
            onClicked: dialog.close()
        },
        PushButton {
            width: Math.min(implicitWidth, parent.width)
            look: "link"
            visible: dialog.itemId !== ""
            text: dialog.isFolder ? qsTr("Delete this folder") : qsTr("Delete this project")
            onClicked: {
                dialog.close()
                dialog.removing()
            }
        }
    ]
}
