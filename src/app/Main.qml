// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import BassetHound

Window {
    id: window

    // Follows the system's light or dark setting. "--theme" can override it.
    property string theme: ""
    // Opens the list of what can go on the chart, for pictures of the app.
    property bool showList: false
    // The same for the groups of moods.
    property bool showGroups: false
    // Opens every part of an answer, "help" or "answers", on the chart.
    property string unfold: ""
    // And for the guide to recipes.
    property bool showGuide: false

    width: 900
    height: 700
    minimumWidth: 320
    minimumHeight: 400
    visible: true
    flags: App.windowFlags
    title: App.projectName === "" ? qsTr("Basset Hound") : qsTr("%1 - Basset Hound").arg(App.projectName)
    color: Theme.back

    SystemPalette { id: system }
    Binding {
        target: Theme
        property: "dark"
        value: window.theme === "" ? system.window.hslLightness < 0.5 : window.theme === "dark"
    }

    // A small chart with many strips is hard to read.
    Binding {
        target: App.layerList
        property: "limit"
        value: window.width < 700 ? 3 : 5
    }

    Binding {
        target: App.yesNo
        property: "limit"
        value: window.width < 700 ? 3 : 4
    }

    // The parts of a phone's screen that the status bar and corners cover.
    WindowEdges {
        id: edges
        window: window
    }

    // A window over the page makes its own room for the keyboard.
    readonly property bool isTypingOnPage: {
        let item = activeFocusItem
        if (!item || item.cursorRectangle === undefined)
            return false
        while (item && item !== pages)
            item = item.parent
        return item === pages
    }
    Binding {
        target: Keyboard
        property: "window"
        value: window
    }

    Loader {
        id: pages
        anchors {
            fill: parent
            topMargin: edges.top
            bottomMargin: window.isTypingOnPage ? Keyboard.covers : 0
            leftMargin: edges.left
            rightMargin: edges.right
        }
        source: App.page === "chart" ? "qml/ChartPage.qml"
            : App.page === "log" ? "qml/LogPage.qml"
            : App.page === "entries" ? "qml/EntriesPage.qml"
            : App.page === "memory" ? "qml/MemoryPage.qml"
            : App.page === "recipes" ? "qml/RecipesPage.qml"
            : App.page === "choose" ? "qml/ChoosePage.qml"
            : App.page === "ask" ? "qml/WizardPage.qml"
            : App.page === "tidy" ? "qml/TidyPage.qml"
            : App.page === "data" ? "qml/ManagePage.qml"
            : App.page === "check" ? "qml/CheckPage.qml"
            : App.page === "import" ? "qml/ImportPage.qml"
            : App.page === "mydata" ? "qml/MyDataPage.qml"
            : "qml/ProjectsPage.qml"
        // Pages scroll, so only their last line has to stay clear of the bottom.
        onLoaded: {
            item.bottomEdge = Qt.binding(() => window.isTypingOnPage && Keyboard.covers > 0 ? 0 : edges.bottom)
            if (window.showList && App.page === "chart")
                item.openList()
            if (window.showGroups && App.page === "chart")
                item.openGroups()
            if (window.unfold !== "" && App.page === "chart") {
                item.unfolded = true
                if (window.unfold === "help")
                    item.openHelp()
                else if (window.unfold === "answers")
                    item.openAnswers()
            }
            if (window.showGuide && App.page === "recipes")
                item.isReading = true
        }
    }

    ProblemDialog {}
    DeleteDataDialog {}
}
