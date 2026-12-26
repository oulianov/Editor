// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "EnemyGroupWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * A monster group: its name, its members on the battle screen (dragged
 * there; the right button hides one at the start of the battle), the
 * monsters added from their list, the terrains where it is met, and its
 * battle events: pages of commands, each with its trigger. The test battle
 * against it opens from here (TestBattleDialog.qml).
 */
DatabaseEntryPage {
    id: root
    // its canvas or list as large as the page
    fillHeight: true

    /** Its index in the troops */
    readonly property int troopIndex: entry ? Number(entry.pathPrefix.split("/")[2] ?? -1) : -1
    readonly property alias pageEditor: pageEditor

    /** What the window remembers of it: the page and the line of its commands */
    function viewState() {
        return { page: tabPages.currentIndex, commands: pageEditor.commandList.viewState() }
    }
    function restoreViewState(state) {
        if (state && state.page >= 0) {
            tabPages.currentIndex = state.page
            pageEditor.commandList.restoreViewState(state.commands)
        }
    }

    /** A button beside the battle screen or the pages */
    component SideButton: Ez.Button {
        property string toolTip
        Layout.fillWidth: true
        Controls.ToolTip.visible: hovered && toolTip !== ""
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        Controls.ToolTip.text: toolTip
    }

    Ez.TroopEditor {
        id: troop
        database: root.database
        troop: root.troopIndex
        // the commands of the pages are found again where they went
        onPagesMoved: Qt.callLater(pageEditor.refresh)
        onChanged: Qt.callLater(pageEditor.battlePage.refresh)
    }
    Ez.JsonField {
        id: backdrop
        source: root.database
        path: "system/battletest_background"
    }
    onTroopIndexChanged: tabPages.currentIndex = 0

    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: Ez.Metrics.sectionSpacing

        Ez.Section {
            objectName: "groupName"
            title: qsTr("Name")
            RowLayout {
                spacing: Ez.Metrics.columnSpacing
                Layout.fillWidth: true
                Ez.TextField {
                    id: name
                    objectName: "lineName"
                    jsonData: root.entry
                    key: "name"
                    limit: 20
                    Layout.fillWidth: true
                }
                Ez.Button {
                    objectName: "pushAutoName"
                    text: qsTr("Autoname Group")
                    onClicked: root.entry.set("name", troop.autoName())
                }
            }
        }

        Controls.SplitView {
            id: split

            // a line between the two parts, apart from them
            readonly property int handleHeight: 2 * Ez.Metrics.sectionSpacing + 1

            orientation: Qt.Vertical
            handle: Item {
                implicitHeight: split.handleHeight
                Rectangle {
                    y: Ez.Metrics.sectionSpacing
                    width: parent.width
                    height: 1
                    color: Ez.Metrics.sectionBorderColor
                }
            }
            // never smaller than its buttons and lists need (a SplitView does
            // not ask for it itself): a smaller window scrolls the page
            Layout.minimumWidth: Math.max(members.implicitWidth, events.implicitWidth)
            Layout.minimumHeight: members.implicitHeight + events.Controls.SplitView.minimumHeight + handleHeight
            Layout.fillWidth: true
            Layout.fillHeight: true

            // the members, the buttons, the monsters and the terrains
            RowLayout {
                id: members
                objectName: "widgetMembers"
                spacing: Ez.Metrics.sectionSpacing
                // its buttons are never cut
                Controls.SplitView.minimumHeight: implicitHeight
                Controls.SplitView.preferredHeight: implicitHeight + 40

                Item {
                    id: screenFrame
                    implicitWidth: 240
                    implicitHeight: 180
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 160

                    Ez.TroopCanvas {
                        id: canvas
                        objectName: "graphicsTroop"
                        database: root.database
                        troop: root.troopIndex
                        backdrop: backdrop.value ?? ""
                        transformOrigin: Item.TopLeft
                        scale: Math.min(screenFrame.width / 320, screenFrame.height / 240)
                        x: (screenFrame.width - 320 * scale) / 2
                        y: (screenFrame.height - 240 * scale) / 2
                        onContextMenuRequested: (member, x, y) => {
                            memberMenu.member = member
                            memberMenu.popupAt(canvas, x, y)
                        }
                    }
                    // over the frame: the canvas is scaled
                    Controls.ToolTip.visible: canvasHover.hovered && !memberMenu.visible
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    Controls.ToolTip.text: qsTr("Drag the monsters to place them. Right-click a monster to hide it at the start of the battle.")
                    HoverHandler {
                        id: canvasHover
                    }
                    Ez.ContextMenu {
                        id: memberMenu
                        property int member: -1
                        Controls.MenuItem {
                            objectName: "actionInvisible"
                            text: qsTranslate("EnemyGroupView", "Invisible")
                            checkable: true
                            checked: memberMenu.visible && troop.memberInvisible(memberMenu.member)
                            onTriggered: troop.setMemberInvisible(memberMenu.member, !troop.memberInvisible(memberMenu.member))
                        }
                    }
                }

                ColumnLayout {
                    spacing: Ez.Metrics.rowSpacing
                    Layout.alignment: Qt.AlignTop
                    // as wide as its widest button
                    Layout.fillWidth: false

                    SideButton {
                        objectName: "pushAdd"
                        text: qsTr("< Add")
                        onClicked: root.addMember()
                    }
                    SideButton {
                        objectName: "pushRemove"
                        text: qsTr("Remove >")
                        // the selected monster, else the last one
                        onClicked: troop.removeMember(canvas.selectedMember)
                    }
                    SideButton {
                        objectName: "pushRemoveAll"
                        text: qsTr("Remove All")
                        onClicked: troop.removeAllMembers()
                    }
                    SideButton {
                        objectName: "pushAutoAlign"
                        text: qsTr("Auto-Align")
                        onClicked: troop.autoAlign()
                    }
                    // automatic alignment and random appearance only exist in RPG Maker 2003
                    Ez.Section {
                        objectName: "groupAlignment"
                        title: qsTr("Alignment")
                        enabled: root.rpg2k3
                        Ez.RadioGroup {
                            jsonData: root.entry
                            key: "auto_alignment"
                            choices: [{ name: "radioManual", text: qsTr("Manual") },
                                      { name: "radioAutomatic", text: qsTr("Automatic") }]
                        }
                    }
                    Ez.CheckBox {
                        objectName: "checkRandom"
                        text: qsTr("Random")
                        jsonData: root.entry
                        key: "appear_randomly"
                        enabled: root.rpg2k3
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                        Controls.ToolTip.text: qsTr("Some monsters of the group are randomly left out of the battle")
                    }
                    SideButton {
                        objectName: "pushChangeBackdrop"
                        text: qsTr("Change BG")
                        toolTip: qsTr("Background of this view and of the test battles")
                        // RPG Maker keeps it in the database: the background of the test battles
                        onClicked: {
                            const choice = Ez.Pickers.pickFile({ folder: "Backdrop", preview: "Image", name: backdrop.value ?? "" }, this)
                            if (choice) {
                                backdrop.value = choice.name
                            }
                        }
                    }
                    SideButton {
                        objectName: "pushTestBattle"
                        text: qsTr("Test Battle")
                        toolTip: qsTr("Fights this monster group in the EasyRPG Player")
                        onClicked: Ez.Editor.exec("TestBattleDialog", { database: root.database, troopId: root.troopIndex + 1 }, this)
                    }
                }

                ColumnLayout {
                    spacing: Ez.Metrics.sectionSpacing
                    Layout.fillHeight: true
                    Layout.preferredWidth: 150

                    Ez.ColumnList {
                        id: enemies
                        listName: "listEnemies"
                        model: root.database ? root.database.list("enemies") : null
                        columns: [{ role: "text" }]
                        currentRow: 0
                        visibleLines: 6
                        onPicked: row => currentRow = row
                        onActivated: row => root.addMember()
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                    }
                    Ez.Section {
                        objectName: "groupTerrain"
                        title: qsTr("Habitat")
                        framed: false
                        Layout.fillHeight: true

                        Ez.ArrayTable {
                            id: terrains
                            objectName: "listTerrains"
                            readonly property var names: root.database ? root.database.list("terrains") : null
                            rows: names ? names.count : 0
                            source: root.entry
                            showHeader: false
                            visibleRows: 4
                            columns: [
                                { name: "checkTerrain", checked: row => troop.terrainAllowed(row),
                                  toggle: (row, on) => troop.setTerrainAllowed(row, on),
                                  text: row => terrains.names.str(row + "/name") },
                            ]
                            implicitWidth: 130
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                        }
                    }
                }
            }

            // the battle events: a tab per page
            Ez.Section {
                id: events
                objectName: "groupEvents"
                title: qsTr("Battle Events")
                Controls.SplitView.fillHeight: true
                Controls.SplitView.minimumHeight: 150

                RowLayout {
                    spacing: Ez.Metrics.sectionSpacing
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        spacing: Ez.Metrics.rowSpacing
                        Layout.alignment: Qt.AlignTop
                        Layout.fillWidth: false

                        SideButton {
                            objectName: "pushNewPage"
                            text: qsTr("New Page")
                            onClicked: root.showPage(troop.newPage())
                        }
                        SideButton {
                            objectName: "pushCopyPage"
                            text: qsTr("Copy Page")
                            onClicked: troop.copyPage(tabPages.currentIndex)
                        }
                        SideButton {
                            objectName: "pushPastePage"
                            text: qsTr("Paste Page")
                            enabled: troop.canPastePage
                            // after the current page
                            onClicked: root.showPage(troop.pastePage(tabPages.currentIndex))
                        }
                        SideButton {
                            objectName: "pushDeletePage"
                            text: qsTr("Delete Page")
                            onClicked: root.showPage(troop.deletePage(tabPages.currentIndex))
                        }
                    }

                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Ez.TabBar {
                            id: tabPages
                            objectName: "tabPages"
                            Layout.fillWidth: true
                            Repeater {
                                model: troop.pageCount
                                Ez.TabButton {
                                    required property int index
                                    text: String(troop.pageId(index))
                                }
                            }
                        }
                        BattlePageEditor {
                            id: pageEditor
                            session: troop.session
                            troopIndex: root.troopIndex
                            pageIndex: Math.min(tabPages.currentIndex, troop.pageCount - 1)
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.topMargin: Ez.Metrics.rowSpacing
                        }
                    }
                }
            }
        }
    }

    /**
     * The battle page of an ID and a line of its commands selected (the
     * Search's results: start.battlePage, start.line; -1: no line)
     */
    function showLine(start) {
        for (let i = 0; i < troop.pageCount; ++i) {
            if (troop.pageId(i) === start.battlePage) {
                showPage(i)
                if (start.line >= 0) {
                    Qt.callLater(() => pageEditor.commandList.selectIndex(start.line))
                    Qt.callLater(() => pageEditor.commandList.view.forceActiveFocus())
                }
                return
            }
        }
    }
    /** Shows a page (after it was added, pasted or deleted) */
    function showPage(index) {
        if (index >= 0) {
            tabPages.currentIndex = index
        }
        pageEditor.refresh()
    }
    /** The monster chosen in the list, in the middle of the screen, selected */
    function addMember() {
        const index = troop.addMember(enemies.currentRow + 1)
        if (index >= 0) {
            canvas.selectedMember = index
        }
    }
}
