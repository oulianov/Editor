// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "EventDialog"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * The event window of a map event (RPG Maker's event editor): its name, its
 * pages in tabs (New, Copy, Paste, Delete and Clear Page), each page's
 * settings and commands (EventPageEditor), and OK, Cancel, Apply. Over an
 * EventEditorController, which the map made (EventWindow::exec): Apply
 * puts the event on the map at once, OK when it closes.
 *
 * As in RPG Maker 2003, Ctrl+Tab switches pages, and PgUp / PgDn move in
 * the commands from anywhere in the window (away from them, the first
 * press only goes back to them).
 *
 * The tabs have a right-click menu (the buttons', on the page clicked), are
 * dragged to move their page, and end with a "+" that adds a page. Undo and
 * redo take back the steps of the window in order, those of the pages and
 * those of the commands (EventEditorController).
 *
 * The event changed by another program while it is open is shown again,
 * asking first when it was changed here; removed, the window closes.
 */
Ez.DialogWindow {
    id: root

    required property Ez.EventEditorController controller
    /** The chipset of the map: the tiles a page can show */
    property int chipsetId: 0
    /** What the window showed last time: {page, views: [a page's line and scroll]} */
    property var viewState: ({})
    /** A line of the page shown to select first (from 0), -1: as last time */
    property int selectLine: -1
    /** The width of the settings of the pages, the splitter's */
    property real settingsWidth: 0
    /** The size the window had last time */
    property size savedSize: Qt.size(0, 0)

    /** The page to show is known (Component.onCompleted): the pages load
     *  from then on, not while the tabs are made (they pass by every page) */
    property bool pagesReady: false
    /** The page shown (its editor), null while it loads */
    readonly property var currentEditor: pageRepeater.count > tabs.currentIndex && tabs.currentIndex >= 0
                                         ? (pageRepeater.itemAt(tabs.currentIndex) as Loader)?.item ?? null : null

    /** What it shows, kept by EventWindow::exec for the next time */
    function saveViewState() {
        captureView()
        return { page: controller.currentPage, views: controller.pageViews() }
    }
    function captureView() {
        const page = controller.currentPage
        if (currentEditor && page >= 0) {
            controller.setPageView(page, currentEditor.commandList.viewState())
        }
    }
    /** The previous (-1) or next (1) page */
    function switchPage(step) {
        if (controller.pageCount > 0) {
            captureView()
            controller.switchPage(step)
        }
    }
    /** PgUp, PgDn: in the commands, which they go back to first */
    function pageKey(up) {
        const commands = currentEditor ? currentEditor.commandList : null
        if (!commands) {
            return
        }
        if (commands.view.activeFocus) {
            commands.pageStep(up)
        }
        commands.view.forceActiveFocus()
    }
    /** A page chosen in the tabs */
    function showPage(index) {
        if (index !== controller.currentPage) {
            captureView()
            controller.currentPage = index
        }
    }
    /** The line and the scroll of a page, in its editor (none: made when first shown) */
    function showPageView(index) {
        const page = (pageRepeater.itemAt(index) as Loader)?.item as EventPageEditor
        page?.commandList.restoreViewState(controller.pageView(index))
    }
    /** After a step: the pages may be at another place, and their tabs made again */
    function stepShown() {
        for (let i = 0; i < pageRepeater.count; ++i) {
            showPageView(i)
        }
        // to the commands from a field (it would keep Ctrl+Z for its text) or
        // from an editor that is gone; a button or a tab keeps the focus
        if (!(activeFocusItem instanceof Controls.AbstractButton)) {
            currentEditor?.commandList.view.forceActiveFocus()
        }
    }
    Connections {
        target: root.controller
        function onPagesAboutToChange() {
            root.captureView()
        }
        function onStepDone() {
            Qt.callLater(root.stepShown)
        }
    }

    objectName: "EventDialog"
    // its controller holds the lock of its map while it is open
    // (EditLock::Event): the maps can still be read again meanwhile
    ownEditLock: true
    title: controller.title
    flags: Qt.Dialog | Qt.WindowTitleHint | Qt.WindowCloseButtonHint | Qt.WindowMinMaxButtonsHint
    standardButtons: Controls.DialogButtonBox.Ok | Controls.DialogButtonBox.Cancel
                     | Controls.DialogButtonBox.Apply | Controls.DialogButtonBox.Help
    helpTopic: "event-editor"
    // the size of last time, else 980x640 (higher when the settings of the
    // page need it), on the screen
    readonly property real firstHeight: Math.max(640, minimumHeight + Math.ceil((currentEditor as EventPageEditor)?.scrolledHeight ?? 0))
    preferredWidth: Math.min(savedSize.width > 0 ? savedSize.width : 980, Screen.desktopAvailableWidth * 0.95)
    height: Math.max(minimumHeight, Math.min(savedSize.height > 0 ? savedSize.height : firstHeight, Screen.desktopAvailableHeight * 0.95))
    buttons: [
        Ez.Button {
            // the script of the page, for games edited with rpgsync
            readonly property string reason: root.controller.mapId > 0 ? root.currentEditor?.commandEditor.scriptUnavailableReason() ?? "" : ""
            objectName: "openScript"
            text: qsTr("Open Script")
            visible: root.controller.mapId > 0
            // greyed without rpgsync, the tooltip says how to set it up
            enabled: reason === ""
            Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ActionRole
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            Controls.ToolTip.text: reason !== "" ? reason : qsTr("Open the script of this page at the selected command (Ctrl+Shift+O in the list)")
            onClicked: root.currentEditor?.commandList.openScript()
        }
    ]

    // OK: on the map when the event changed (a new event even unchanged), as RPG Maker
    onAccepting: root.controller.ok()
    Connections {
        target: root.buttonBox
        function onApplied() {
            // on the map now, like RPG Maker; later changes compare to it
            root.controller.apply()
        }
    }

    Component.onCompleted: {
        controller.setPageViews(viewState.views ?? [])
        const page = Number(viewState.page ?? 0)
        controller.currentPage = Math.max(0, Math.min(page, controller.pageCount - 1))
        pagesReady = true
        Qt.callLater(() => root.lineName.forceActiveFocus())
    }
    readonly property alias lineName: name
    /** The icons of the page buttons, those of the menu of the tabs */
    readonly property string iconFolder: Ez.Metrics.palette.window.hslLightness < 0.5 ? "qrc:/dark/" : "qrc:/bright/"

    // Another program changed the event while it is open
    Connections {
        target: root.controller
        function onReloadPendingChanged() {
            if (root.controller.reloadPending) {
                root.showMessage("reload", reloadQuestion)
            }
        }
        function onRemoved() {
            root.showMessage("removed", removedMessage)
        }
    }
    // the messages are made the first time they are shown (rarely)
    property var messages: ({})
    function showMessage(name, component) {
        if (!messages[name]) {
            messages[name] = component.createObject(root.contentItem)
        }
        messages[name].open()
    }
    Component {
        id: reloadQuestion
        Ez.MessageDialog {
            title: qsTr("Event changed on disk")
            text: qsTr("This event was changed by another program.\nShow the new version and discard your changes?")
            standardButtons: Controls.Dialog.Yes | Controls.Dialog.No
            onAccepted: root.controller.acceptReload()
            onRejected: root.controller.rejectReload()
        }
    }
    Component {
        id: removedMessage
        Ez.MessageDialog {
            title: qsTr("Event removed")
            text: qsTr("This event was removed from the map by another program.")
            onClosed: root.reject()
        }
    }

    // Ctrl+Tab switches pages, PgUp / PgDn move in the commands
    Shortcut {
        sequence: "PgUp"
        onActivated: root.pageKey(true)
    }
    Shortcut {
        sequence: "PgDown"
        onActivated: root.pageKey(false)
    }
    // Ctrl+Shift+Tab as well as Ctrl+Shift+Backtab (a Shift+Tab typed)
    Shortcut {
        // Qt's Ctrl is Command on macOS (Command+Tab switches applications):
        // the Control key of RPG Maker's Ctrl+Tab is Meta there
        sequences: Qt.platform.os === "osx" ? [StandardKey.PreviousChild, "Ctrl+Shift+Tab", "Meta+Shift+Tab", "Meta+Shift+Backtab"]
                                            : [StandardKey.PreviousChild, "Ctrl+Shift+Tab"]
        onActivated: root.switchPage(-1)
        // a platform whose standard keys have it too
        onActivatedAmbiguously: root.switchPage(-1)
    }
    Shortcut {
        sequences: Qt.platform.os === "osx" ? [StandardKey.NextChild, "Meta+Tab"] : [StandardKey.NextChild]
        onActivated: root.switchPage(1)
    }
    // a text field undoes what was typed in it first
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: root.controller.canUndo && tabs.dragFrom < 0
        onActivated: root.controller.undo()
    }
    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: root.controller.canRedo && tabs.dragFrom < 0
        onActivated: root.controller.redo()
    }

    RowLayout {
        spacing: Ez.Metrics.columnSpacing * 2
        Layout.fillWidth: true

        ColumnLayout {
            spacing: 2
            Layout.alignment: Qt.AlignBottom

            Ez.Label {
                objectName: "labelName"
                text: qsTr("Name:")
            }
            RowLayout {
                spacing: Ez.Metrics.columnSpacing

                Ez.TextField {
                    id: name
                    objectName: "lineName"
                    Layout.preferredWidth: 141
                    Binding on text {
                        value: root.controller.name
                        restoreMode: Binding.RestoreNone
                    }
                    onTextEdited: root.controller.name = text
                    // nothing typed to undo or redo: the window's steps
                    Keys.onPressed: (event) => {
                        if (event.matches(StandardKey.Undo) && !canUndo) {
                            root.controller.undo()
                            event.accepted = true
                        } else if (event.matches(StandardKey.Redo) && !canRedo) {
                            root.controller.redo()
                            event.accepted = true
                        }
                    }
                }
                // where it is on the map, as RPG Maker writes cells
                Ez.Label {
                    objectName: "labelPosition"
                    text: "(%1,%2)".arg(String(root.controller.x).padStart(3, "0")).arg(String(root.controller.y).padStart(3, "0"))
                    color: Ez.Metrics.mutedTextColor
                }
            }
        }
        RowLayout {
            spacing: Ez.Metrics.columnSpacing
            Layout.alignment: Qt.AlignBottom

            Ez.Button {
                objectName: "pushNewPage"
                text: qsTr("New Page")
                icon.source: root.iconFolder + "list-add"
                enabled: root.controller.canNewPage
                onClicked: root.controller.newPage()
            }
            Ez.Button {
                objectName: "pushCopyPage"
                text: qsTr("Copy Page")
                icon.source: root.iconFolder + "edit-copy"
                enabled: root.controller.pageCount > 0
                onClicked: root.controller.copyPage()
            }
            Ez.Button {
                objectName: "pushPastePage"
                text: qsTr("Paste Page")
                icon.source: root.iconFolder + "edit-paste"
                enabled: root.controller.canPastePage
                onClicked: root.controller.pastePage()
            }
            Ez.Button {
                objectName: "pushDeletePage"
                text: qsTr("Delete Page")
                icon.source: root.iconFolder + "edit-delete"
                enabled: root.controller.canDeletePage
                onClicked: root.controller.deletePage()
            }
            Ez.Button {
                objectName: "pushClearPage"
                text: qsTr("Clear Page")
                icon.source: root.iconFolder + "edit-clear-red"
                enabled: root.controller.canClearPage
                onClicked: root.controller.clearPage()
            }
        }
        Item {
            Layout.fillWidth: true
        }
    }

    // The menu of the tabs: on the page shown, the one clicked
    component PageItem: Ez.EditMenuItem {
        // greyed as the buttons, its icon too (Breeze keeps the color of the text)
        opacity: enabled ? 1 : Ez.Metrics.disabledOpacity
    }
    Ez.ContextMenu {
        id: pageMenu
        objectName: "menuEventPage"

        PageItem {
            objectName: "actionPageCopy"
            kind: "copy"
            text: qsTr("Copy Page")
            enabled: root.controller.pageCount > 0
            onTriggered: root.controller.copyPage()
        }
        PageItem {
            objectName: "actionPagePaste"
            kind: "paste"
            text: qsTr("Paste Page")
            enabled: root.controller.canPastePage
            onTriggered: root.controller.pastePage()
        }
        Controls.MenuSeparator {}
        PageItem {
            objectName: "actionPageDelete"
            kind: "delete"
            text: qsTr("Delete Page")
            destructive: true
            enabled: root.controller.canDeletePage
            onTriggered: root.controller.deletePage()
        }
        PageItem {
            objectName: "actionPageClear"
            kind: "clear"
            text: qsTr("Clear Page")
            destructive: true
            enabled: root.controller.canClearPage
            onTriggered: root.controller.clearPage()
        }
    }

    ColumnLayout {
        spacing: 0
        Layout.fillWidth: true
        Layout.fillHeight: true

        // the pages, numbered from 1 in order (as RPG Maker saves them)
        Ez.TabBar {
            id: tabs
            objectName: "tabEventPages"
            Layout.fillWidth: true
            // more tabs than fit scroll, they do not widen the window
            Layout.preferredWidth: 0
            addable: true
            addEnabled: root.controller.canNewPage
            addToolTip: qsTr("New Page")
            onAddRequested: root.controller.addPage()
            tabMenu: pageMenu
            movable: true
            onTabPicked: (index) => root.showPage(index)
            onTabMoved: (from, to) => root.controller.movePage(from, to)
            /** For the scripts (move-tab): as the tab dragged */
            function moveTab(from, to) {
                root.showPage(from)
                root.controller.movePage(from, to)
            }
            Binding on currentIndex {
                value: root.controller.currentPage
                restoreMode: Binding.RestoreNone
            }

            Repeater {
                model: root.controller.pageCount
                Ez.TabButton {
                    required property int index
                    text: String(index + 1)
                    width: Math.max(implicitWidth, 60)
                    // the user's choice only: the tabs made again when the
                    // pages change pass by other pages
                    onClicked: root.showPage(index)
                }
            }
        }

        StackLayout {
            currentIndex: tabs.currentIndex
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Ez.Metrics.sectionSpacing

            Repeater {
                id: pageRepeater
                model: root.controller.pageCount

                // a page is made when first shown, then kept (its changes
                // are the controller's: a page not made yet loses none)
                Loader {
                    id: loader

                    required property int index
                    property bool loaded: false

                    active: root.pagesReady && (root.controller.currentPage === index || loaded)
                    onLoaded: {
                        loaded = true
                        const page = item as EventPageEditor
                        const place = index
                        // the line asked for (a search), else as last time
                        if (root.selectLine >= 0 && index === root.controller.currentPage) {
                            const line = root.selectLine
                            root.selectLine = -1
                            Qt.callLater(() => {
                                page.commandList.selectIndex(line)
                                page.commandList.view.forceActiveFocus()
                            })
                        } else {
                            Qt.callLater(() => root.showPageView(place))
                        }
                    }
                    sourceComponent: EventPageEditor {
                        controller: root.controller
                        pageIndex: loader.index
                        chipsetId: root.chipsetId
                        settingsWidth: root.settingsWidth
                        onSettingsWidthChanged: root.settingsWidth = settingsWidth
                    }
                }
            }
        }
    }
}
