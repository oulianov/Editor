// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "SearchComboBox"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * An entry of a database list ("0012: Potion"), "(None)" first when
 * noneText is set: with jsonData and key the number of the data is the
 * ID of the entry chosen (noneValue for none).
 *
 *   Ez.RefComboBox {
 *       database: page.database; listKey: "items"
 *       noneText: qsTr("(None)")
 *       jsonData: page.entry; key: "item_id"
 *   }
 *
 * Its drop-down (the arrow, Space, Alt+Down, F4) is the entry picker of
 * RPG Maker's lists: a search over the numbers and names (searchField,
 * focused) above the list (searchList, the entry of the box marked and
 * shown), and Array Size at the bottom (searchArraySize, the list of the
 * database the box shows: the window's copy, as the list pane resizes it).
 * In the list: Up, Down, Page Up, Page Down, Home and End move, Return
 * chooses (the entry of the number typed, else the first match), Escape
 * leaves the entry as it is.
 *
 * pickable puts a "..." in the frame of the box, between its text and its
 * arrow (pickName, pickText, pickToolTip): the entry picker on the list
 * (Ez.Pickers.pickEntry, on the copy of the database window, or
 * pickHandler), where the entries are also renamed; the one chosen is the
 * box's (picked(id)). There (renamable), typing on the box renames the
 * entry it shows, as the picker does (F2: the name as it is): its text
 * becomes a field (objectName + "Name") after the number, Return or
 * leaving it writes the name to the list, Escape leaves it as it was.
 * Elsewhere typing opens the search with what is typed.
 *
 * With openRange (the games of the Maniac Patch), a number typed in the
 * search that no entry has gets a line of its own after the matches
 * (searchNumber), chosen as an entry. A negative one is a switch, variable
 * or string variable of the event itself: "-0003: Self switch 3". One past
 * the end of the list ("9999: ?") has the badge of the numbers out of their
 * range (Ez.RangeTag, objectName + "Range"). The box shows such an ID of the
 * data the same way.
 *
 * A list of heroes shows each hero's face before their name, small, in the
 * box and in its drop-down (objectName + "Face": the one of the box). The
 * same for the choices that have a graphic of a CharSet, the events of a map
 * (charset, charsetIndex, facing, frame: CommandEditSession::eventChoice;
 * objectName + "Charset").
 */
Ez.ComboBox {
    id: root

    /** The database (a JsonView) and the pointer of the list in it */
    property var database: null
    property string listKey: ""
    /** The first line standing for none ("": none) and its ID */
    property string noneText: ""
    property int noneValue: 0
    /** A "..." in the frame of the box, opening the entry picker */
    property bool pickable: false
    /** The objectName of the "..." */
    property string pickName: objectName + "Pick"
    /** The text of the "...", for a pickHandler doing something else than the entry picker */
    property string pickText: "..."
    /** Its tool tip, a sentence */
    property string pickToolTip: listKey === "switches" ? qsTr("Opens the window of the switches, to choose one or to rename them")
        : listKey === "variables" ? qsTr("Opens the window of the variables, to choose one or to rename them")
        : listKey === "maniac_string_variables" ? qsTr("Opens the window of the string variables, to choose one or to rename them")
        : qsTr("Opens the window of the list, to choose an entry or to rename the entries")
    /** The title of the picker (empty: the name of the list) */
    property string pickTitle: ""
    readonly property alias pickButton: pick
    /**
     * A function that picks the entry instead (a command editor's session,
     * whose database is its own): it writes the entry and returns its ID,
     * null when cancelled
     */
    property var pickHandler: null
    /** Typing renames the entry shown: where the picker renames them, a list of the database */
    property bool renamable: pickable && database !== null && listKey !== "" && !listKey.includes("/")
    /** Array Size in the drop-down: the whole list of the database is shown */
    property bool resizable: database !== null && listKey !== "" && !listKey.includes("/")
                             && choices === undefined && ids === undefined

    /** An ID the list does not have can be chosen: the switches, variables and strings of the commands (jsonData) */
    property bool openRange: false
    /** The ID of the data the list does not have (openRange; null: none; 0 stays empty: none chosen) */
    readonly property var unlisted: openRange && enabled && model && idField.valid && currentIndex < 0
                                    && Number(idField.value) !== 0 ? Number(idField.value) : null

    /** Only the entries of these IDs (the equipment among the items...); undefined: all */
    property var ids: undefined
    /** Entries of another list than the database's ([{text, value}]), searched the same way */
    property var choices: undefined

    /** The heroes have their face before their name */
    readonly property bool showsFaces: listKey === "actors" && database !== null && choices === undefined
    readonly property var faceList: showsFaces ? database.list("actors") : null
    /** The side of a face, as an icon of a list */
    readonly property int faceSize: 16
    /** The room of a face before a name */
    readonly property real facePart: showsFaces ? faceSize + spacing : showsCharsets ? charsetWidth + spacing : 0
    /** The choices with a graphic of a CharSet, by value (the events of a map) */
    readonly property var charsets: {
        const found = {}
        for (const one of choices ?? []) {
            if (one.charset !== undefined) {
                found[one.value] = one
            }
        }
        return found
    }
    readonly property bool showsCharsets: Object.keys(charsets).length > 0
    /** A cell of a CharSet (24 x 32) made small, as an icon of a list */
    readonly property int charsetWidth: 15
    readonly property int charsetHeight: 20
    /** Changes when a hero changes (their face read again) */
    property int faceRevision: 0
    Connections {
        target: root.showsFaces ? root.database : null
        function onValueChanged(jsonPtr) {
            if (jsonPtr.includes("actors") && jsonPtr.includes("face_")) {
                root.faceRevision++
            }
        }
    }
    /** The FaceSet and the face of a hero ({name: ""} for none) */
    function faceOf(id) {
        void root.faceRevision
        if (!faceList || id < 1 || id > faceList.count) {
            return { name: "", index: 0 }
        }
        return { name: faceList.str((id - 1) + "/face_name"), index: faceList.num((id - 1) + "/face_index") }
    }

    /** The name of an entry is being typed */
    readonly property bool renaming: nameEditor.visible
    /** The ID of the entry shown (-1: none shown) */
    readonly property int shownId: currentIndex >= 0 ? Number(currentValue) : -1
    /** The list renamed */
    readonly property var nameList: renamable && database ? database.list(listKey) : null
    /** The names RPG Maker lets type, per list (the fields of the database pages) */
    readonly property var nameLimits: ({
        actors: 12, classes: 12, skills: 20, items: 20, enemies: 20, troops: 20, terrains: 16,
        attributes: 8, states: 8, animations: 20, chipsets: 20, commonevents: 20,
        switches: 20, variables: 20, battleranimations: 16, maniac_string_variables: 20
    })

    /** An entry was chosen in the picker (its ID, noneValue for "(None)") */
    signal picked(int id)

    /** Opens the entry picker on the entry shown; the one chosen replaces it */
    function pickEntry() {
        if (pickHandler) {
            const handled = pickHandler()
            if (handled !== null && handled !== undefined) {
                picked(handled)
            }
            return
        }
        if (!database || listKey === "") {
            return
        }
        const shown = currentIndex >= 0 ? Number(currentValue) : noneValue
        const chosen = Ez.Pickers.pickEntry({ list: listKey, id: shown === noneValue && noneText !== "" ? 0 : shown,
                                              none: noneText !== "", title: pickTitle, database: database }, root)
        if (chosen === null || chosen === undefined) {
            return
        }
        const id = chosen === 0 && noneText !== "" ? noneValue : chosen
        if (jsonData && key !== "") {
            jsonData.set(key, id)
        } else {
            currentIndex = indexOfValue(id)
            activated(currentIndex)
        }
        picked(id)
    }

    /** Opens the search, with text typed in it */
    function openSearch(text) {
        search.seed = text
        if (search.opened) {
            search.field.text += text
        } else {
            search.open()
        }
    }
    /** Chooses the entry at a row of the list, as the user does */
    function choose(row) {
        // nothing matches: the search stays open
        if (row < 0) {
            return
        }
        search.close()
        if (row !== currentIndex) {
            currentIndex = row
            activated(row)
        }
    }
    /** The number of a text searched that no entry has (openRange; null: none) */
    function unlistedNumber(text) {
        const typed = openRange && idField.valid ? /^\s*(-?\d+)\s*$/.exec(text) : null
        const id = typed ? Number(typed[1]) : 0
        return id !== 0 && id >= -2147483648 && id <= 2147483647 && found.sourceRowOfValue(id) < 0 ? id : null
    }
    /** An ID without an entry, as the lines of the list */
    function unlistedText(id) {
        const self = { switches: qsTr("Self switch %1"), variables: qsTr("Self variable %1"),
                       maniac_string_variables: qsTr("Self string variable %1") }[listKey]
        return (id < 0 ? "-" : "") + String(Math.abs(id)).padStart(4, "0") + ": " + (id < 0 && self ? self.arg(-id) : "?")
    }
    /** Chooses an ID the list does not have */
    function chooseUnlisted(id) {
        search.close()
        idField.value = id
    }
    /** Array Size of the list: the new entries (or the last one left) shown in the drop-down */
    function resizeList(count) {
        const list = database ? database.list(listKey) : null
        if (!list) {
            return
        }
        const before = list.count
        if (!list.resize(count)) {
            return
        }
        // the whole list, at the first new entry (the last one left)
        search.field.text = ""
        const offset = noneText !== "" ? 1 : 0
        const shown = found.rowOf((count > before ? before : count - 1) + offset)
        search.list.currentIndex = shown
        search.list.positionViewAtIndex(Math.max(0, shown), ListView.Center)
        // the pointer left where the dialog was does not choose a line
        search.pointer = Qt.point(-1, -1)
    }
    /**
     * Starts typing the name of the entry shown, text after it
     *
     * @return false where it cannot be renamed ("(None)", another list)
     */
    function startRename(text) {
        const id = shownId
        if (!renamable || !enabled || !nameList || id < 1 || id > nameList.count || (noneText !== "" && id === noneValue)) {
            return false
        }
        nameEditor.entryId = id
        nameEditor.prefix = String(id).padStart(4, "0") + ": "
        nameEditor.text = nameList.str((id - 1) + "/name") + text
        nameEditor.visible = true
        nameEditor.forceActiveFocus()
        nameEditor.cursorPosition = nameEditor.length
        return true
    }
    /** Ends typing the name: written (commit), else left as it was */
    function finishRename(commit) {
        if (!nameEditor.visible) {
            return
        }
        nameEditor.visible = false
        const list = nameList
        if (commit && list && nameEditor.entryId >= 1 && nameEditor.text !== list.str((nameEditor.entryId - 1) + "/name")) {
            list.rename(nameEditor.entryId - 1, nameEditor.text)
        }
        if (nameEditor.activeFocus) {
            root.forceActiveFocus()
        }
    }

    Ez.JsonField {
        id: idField
        source: root.openRange ? root.jsonData : null
        path: root.key
    }
    displayText: unlisted !== null ? unlistedText(unlisted) : currentText

    model: choices !== undefined ? choiceList : ids === undefined ? entries : allowed
    // the lines of the box's own list: empty items, its drop-down being the
    // search below. The style's pop-up, made anyway under it (Breeze: a
    // ListView as tall as its content, following highlightedIndex), makes one
    // for every entry when it first opens: with the lines of Ez.ComboBox,
    // half a second for thousands of switches. (A delegate is needed: the
    // box's text and count come through it.)
    delegate: Item {}

    // the "..." between the text and the arrow, in the frame of the box
    readonly property real pickPart: pickable ? pick.implicitWidth + spacing : 0
    // the arrow, counted while the box is hidden too (a page of tabs not
    // shown: its window opens as wide as that page needs)
    readonly property real indicatorPart: indicator ? indicator.width + 2 * spacing : 0
    // the badge of an ID the list does not have, before them
    readonly property real rangePart: badge.active ? badge.width + spacing : 0
    rightPadding: horizontalPadding + indicatorPart + pickPart + rangePart
    leftPadding: horizontalPadding + facePart
    Binding {
        target: root.indicator
        property: "x"
        value: root.width - root.horizontalPadding - root.spacing - root.indicator.width
        when: root.indicator !== null && root.pickable
    }

    // F4 and Alt+Down drop the list down, before the window's shortcuts
    // (F4 of a database page: the previous entry)
    Keys.onShortcutOverride: (event) => {
        const modifiers = event.modifiers & (Qt.ControlModifier | Qt.MetaModifier | Qt.AltModifier | Qt.ShiftModifier)
        event.accepted = event.key === Qt.Key_F4 && modifiers === 0 || event.key === Qt.Key_Down && modifiers === Qt.AltModifier
    }
    Keys.onPressed: (event) => {
        const shortcut = event.modifiers & (Qt.ControlModifier | Qt.MetaModifier | Qt.AltModifier)
        if (event.key === Qt.Key_F4 && !shortcut || event.key === Qt.Key_Down && (event.modifiers & Qt.AltModifier)) {
            search.open()
            event.accepted = true
        } else if (event.key === Qt.Key_F2 && !shortcut) {
            event.accepted = root.startRename("")
        } else if (!shortcut && event.text.length > 0 && event.text.trim().length > 0 && event.text.charCodeAt(0) >= 32) {
            // a letter or a digit renames the entry, else starts a search (a space opens it)
            if (!root.startRename(event.text)) {
                root.openSearch(event.text)
            }
            event.accepted = true
        }
    }

    Controls.AbstractButton {
        id: pick
        objectName: root.pickName
        visible: root.pickable
        x: root.width - root.rightPadding + root.rangePart + root.spacing
        y: 1
        height: root.height - 2
        implicitWidth: Math.max(Math.ceil(pickLabel.implicitWidth) + 2 * root.spacing, Math.round(root.height * 0.9))
        width: implicitWidth
        hoverEnabled: true
        // the box keeps the focus
        focusPolicy: Qt.NoFocus
        text: root.pickText
        Controls.ToolTip.visible: hovered && root.pickToolTip !== ""
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        Controls.ToolTip.text: root.pickToolTip
        onClicked: {
            root.finishRename(true)
            root.pickEntry()
        }

        background: Rectangle {
            color: pick.down ? Qt.rgba(Kirigami.Theme.focusColor.r, Kirigami.Theme.focusColor.g, Kirigami.Theme.focusColor.b, 0.3)
                 : pick.hovered ? Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.1)
                 : "transparent"
            // the lines between the text, the "..." and the arrow
            Rectangle {
                x: 0
                y: Ez.Metrics.fieldPadding - 1
                width: 1
                height: parent.height - 2 * y
                color: Ez.Metrics.sectionBorderColor
            }
            Rectangle {
                x: parent.width - 1
                y: Ez.Metrics.fieldPadding - 1
                width: 1
                height: parent.height - 2 * y
                color: Ez.Metrics.sectionBorderColor
            }
        }
        contentItem: Ez.Label {
            id: pickLabel
            text: pick.text
            font: Ez.Metrics.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Loader {
        id: badge
        active: root.unlisted !== null && root.unlisted > 0
        z: 1
        x: root.width - root.rightPadding + root.spacing / 2
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: unlistedBadge
    }
    Component {
        id: unlistedBadge
        Ez.RangeTag {
            objectName: root.objectName + "Range"
            toolTip: qsTr("Out of the list, 1 to %1")
                         .arg(root.database ? root.database.list(root.listKey).count : 0)
        }
    }

    // the name typed over the text of the box, after the number
    Ez.TextField {
        id: nameEditor

        /** The entry renamed and its number ("0003: ") */
        property int entryId: 0
        property string prefix: ""
        /** Where the text of the box starts */
        readonly property real textStart: root.leftPadding + (root.contentItem instanceof TextInput ? (root.contentItem as TextInput).leftPadding : 0)

        objectName: root.objectName + "Name"
        visible: false
        x: 0
        y: 0
        width: root.pickable ? pick.x : root.width - root.rightPadding
        height: root.height
        leftPadding: textStart + prefixLabel.implicitWidth
        limit: root.nameLimits[root.listKey] ?? 0

        Ez.Label {
            id: prefixLabel
            x: nameEditor.textStart
            anchors.verticalCenter: parent.verticalCenter
            text: nameEditor.prefix
            font: nameEditor.font
        }

        // Return and Escape are the field's, not the window's buttons
        Keys.onShortcutOverride: (event) => {
            event.accepted = event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter
        }
        Keys.onReturnPressed: root.finishRename(true)
        Keys.onEnterPressed: root.finishRename(true)
        Keys.onEscapePressed: root.finishRename(false)
        onActiveFocusChanged: {
            if (!activeFocus) {
                root.finishRename(true)
            }
        }
    }

    // the face of the hero shown, before the name (also while it is typed)
    Ez.FaceSetPaintedItem {
        objectName: root.objectName + "Face"
        readonly property var face: root.faceOf(root.shownId)
        visible: root.showsFaces && face.name !== ""
        z: 1
        x: root.horizontalPadding
        anchors.verticalCenter: parent.verticalCenter
        width: root.faceSize
        height: root.faceSize
        // a 48 pixels face made small: smoothed
        smooth: true
        projectData: Ez.ProjectData
        filename: face.name
        cellIndex: face.index
    }
    // the graphic of the event shown, before its name
    Ez.CharSetPaintedItem {
        objectName: root.objectName + "Charset"
        readonly property var entry: root.charsets[root.shownId] ?? null
        visible: entry !== null && entry.charset !== ""
        z: 1
        x: root.horizontalPadding
        anchors.verticalCenter: parent.verticalCenter
        width: root.charsetWidth
        height: root.charsetHeight
        // as the faces: its background as in the file
        opaque: true
        projectData: Ez.ProjectData
        filename: entry ? entry.charset : ""
        cellIndex: entry ? entry.charsetIndex : 0
        facing: entry ? entry.facing : 2
        frame: entry ? entry.frame : 1
    }

    /** The entries of the list, "(None)" first */
    readonly property var entries: !database || listKey === "" ? null
         : noneText !== "" ? database.choices(listKey, noneText, noneValue) : database.list(listKey)
    Ez.ChoiceListModel {
        id: choiceList
        entries: root.choices ?? []
    }
    Ez.EntryFilterModel {
        id: allowed
        sourceModel: root.ids === undefined ? null : root.entries
        // "(None)" stays
        ids: root.ids === undefined ? undefined : (root.noneText !== "" ? [root.noneValue].concat(root.ids) : root.ids)
    }
    Ez.EntryFilterModel {
        id: found
        sourceModel: root.model
    }
    FontMetrics {
        id: lineMetrics
        font: Ez.Metrics.font
    }

    /** The list Array Size resizes (null: not resizable) */
    readonly property var resizedList: resizable && database ? database.list(listKey) : null
    /** Array Size, made the first time it is asked (a box rarely needs it) */
    property Ez.ArraySizeDialog arraySize: null
    function askArraySize() {
        if (!arraySize) {
            arraySize = arraySizeComponent.createObject(root) as Ez.ArraySizeDialog
        }
        arraySize.ask()
    }
    Component {
        id: arraySizeComponent
        Ez.ArraySizeDialog {
            list: root.resizedList
            onConfirmed: (count) => root.resizeList(count)
            // back in the search once answered
            onBusyChanged: if (!busy && search.opened) search.field.forceActiveFocus()
        }
    }

    popup: Controls.Popup {
        id: search

        /** What was typed to open it */
        property string seed: ""
        /** The height of a line of the list (a face fits in it) */
        readonly property real rowHeight: Math.max(lineMetrics.height + 2 * Ez.Metrics.listRowPadding,
                                                   root.showsFaces ? root.faceSize + 2 : root.showsCharsets ? root.charsetHeight + 2 : 0)
        /** The lines shown at most: a long list keeps a tall window, scrolled */
        readonly property int maximumRows: 20
        /** The window's height and the top of the box in it, measured when it opens */
        property real windowHeight: 600
        property real boxTop: 0
        /** Where the pointer was last seen over the lines, in the window (-1: not since it opened) */
        property point pointer: Qt.point(-1, -1)
        /** Its content is made when it first opens (a box rarely opens it), then kept */
        property bool made: false
        readonly property Ez.TextField field: content.item ? content.item.field : null
        readonly property ListView list: content.item ? content.item.list : null

        // below the box, else above it, else as low as the window lets it
        // (a small window: a command editor's)
        y: {
            const below = boxTop + root.height
            if (below + height + margins <= windowHeight) {
                return root.height
            }
            if (boxTop - height - margins >= 0) {
                return -height
            }
            return windowHeight - margins - height - boxTop
        }
        width: Math.max(root.width, 260)
        height: Math.min(implicitHeight, windowHeight - 2 * margins)
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
        // in the window, whatever its size
        margins: 4
        padding: 0
        focus: true
        font: Ez.Metrics.font
        // the Array Size dialog over it is not a click outside
        closePolicy: root.arraySize?.busy ? Controls.Popup.NoAutoClose
                                    : Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutsideParent
        // drawn by its content, flat and opaque, as RPG Maker's lists
        background: null

        onAboutToShow: {
            made = true
            const overlay = Controls.Overlay.overlay
            windowHeight = overlay ? overlay.height : 600
            boxTop = root.mapToItem(null, 0, 0).y
            pointer = Qt.point(-1, -1)
            field.text = ""
            found.filterText = ""
            // the whole list first: the window keeps its size while searching
            list.currentIndex = found.rowOf(root.currentIndex)
        }
        onOpened: {
            field.forceActiveFocus()
            if (seed !== "") {
                field.text = seed
                seed = ""
            } else {
                list.positionViewAtIndex(Math.max(0, list.currentIndex), ListView.Center)
            }
        }
        // back on the box (not once a name is being typed in it)
        onClosed: if (!root.renaming) root.forceActiveFocus()

        contentItem: Loader {
            id: content
            active: search.made
            sourceComponent: searchContent
        }
    }

    // the search and the list of the drop-down
    Component {
        id: searchContent

        Item {
            readonly property alias field: searchField
            readonly property alias list: searchList

            implicitWidth: column.implicitWidth + 2 * column.anchors.margins
            implicitHeight: column.implicitHeight + 2 * column.anchors.margins

            Rectangle {
                anchors.fill: parent
                color: Ez.Metrics.palette.window
                border.color: Ez.Metrics.sectionBorderColor
            }

            ColumnLayout {
                id: column
                anchors.fill: parent
                anchors.margins: 4
                spacing: 4

                Ez.TextField {
                    id: searchField
                    objectName: "searchField"
                    placeholderText: qsTr("Search by number or name")
                    Layout.fillWidth: true
                    onTextChanged: {
                        found.filterText = text
                        if (text.trim() === "") {
                            searchList.currentIndex = found.rowOf(root.currentIndex)
                        } else {
                            // the entry of the number typed, else the first one
                            searchList.currentIndex = found.bestRow()
                        }
                        searchList.positionViewAtIndex(Math.max(0, searchList.currentIndex), ListView.Contain)
                    }
                    Keys.onPressed: (event) => {
                        const rows = searchList.count
                        // the line of a number no entry has: after the last one (-1)
                        const offered = searchList.offered !== null
                        const page = Math.max(1, Math.floor(searchList.height / search.rowHeight) - 1)
                        // Home and End of the list; with Shift they select in the text
                        const plain = !(event.modifiers & Qt.ShiftModifier)
                        let row = searchList.currentIndex
                        if (event.key === Qt.Key_Up) {
                            row = offered && row < 0 ? rows - 1 : Math.max(0, row - 1)
                        } else if (event.key === Qt.Key_Down) {
                            row = offered && (row < 0 || row === rows - 1) ? -1 : Math.min(rows - 1, row + 1)
                        } else if (event.key === Qt.Key_PageUp) {
                            row = Math.max(0, row - page)
                        } else if (event.key === Qt.Key_PageDown) {
                            row = Math.min(rows - 1, row + page)
                        } else if (event.key === Qt.Key_Home && plain) {
                            row = 0
                        } else if (event.key === Qt.Key_End && plain) {
                            row = offered ? -1 : rows - 1
                        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            if (offered && searchList.currentIndex < 0) {
                                root.chooseUnlisted(searchList.offered)
                            } else {
                                root.choose(found.sourceRow(searchList.currentIndex))
                            }
                            event.accepted = true
                            return
                        } else if (event.key === Qt.Key_Escape) {
                            search.close()
                            event.accepted = true
                            return
                        } else {
                            return
                        }
                        event.accepted = true
                        if (rows === 0) {
                            return
                        }
                        searchList.currentIndex = row
                        if (row < 0) {
                            searchList.positionViewAtEnd()
                        } else {
                            searchList.positionViewAtIndex(row, ListView.Contain)
                        }
                    }
                }

                ListView {
                    id: searchList
                    objectName: "searchList"
                    /** The number searched that no entry has (null: none): a line after the matches, the current one at -1 */
                    readonly property var offered: root.count < 0 ? null : root.unlistedNumber(searchField.text)
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    implicitHeight: Math.min(Math.max(1, root.count), search.maximumRows) * search.rowHeight
                    clip: true
                    model: found
                    // the lines scrolled out are used again for the ones coming in
                    reuseItems: true
                    highlightMoveDuration: 0
                    boundsBehavior: Flickable.StopAtBounds
                    Controls.ScrollBar.vertical: Controls.ScrollBar {}

                    // the lines on the color of a list
                    Rectangle {
                        z: -1
                        parent: searchList
                        anchors.fill: parent
                        color: Ez.Metrics.palette.base
                    }

                    delegate: Item {
                        id: line

                        required property string text
                        // the ID: the index of a line is not told again when a search
                        // removes the lines before it
                        required property var value
                        /** The row of the entry in the box */
                        readonly property int row: found.sourceRowOfValue(value)
                        readonly property bool current: ListView.isCurrentItem
                        // the entry of the box
                        readonly property bool chosen: row === root.currentIndex

                        width: ListView.view.width
                        height: search.rowHeight

                        Rectangle {
                            anchors.fill: parent
                            visible: line.current
                            color: Kirigami.Theme.highlightColor
                        }
                        // the face of a hero, the charset of an event: only in the lists
                        // that have them (none in the lists of switches, variables...)
                        Loader {
                            active: root.showsFaces
                            x: Ez.Metrics.listTextPadding
                            anchors.verticalCenter: parent.verticalCenter
                            sourceComponent: Ez.FaceSetPaintedItem {
                                readonly property var face: root.faceOf(Number(line.value))
                                visible: face.name !== ""
                                width: root.faceSize
                                height: root.faceSize
                                smooth: true
                                projectData: Ez.ProjectData
                                filename: face.name
                                cellIndex: face.index
                            }
                        }
                        Loader {
                            active: root.showsCharsets
                            x: Ez.Metrics.listTextPadding
                            anchors.verticalCenter: parent.verticalCenter
                            sourceComponent: Ez.CharSetPaintedItem {
                                readonly property var entry: root.charsets[Number(line.value)] ?? null
                                visible: entry !== null && entry.charset !== ""
                                width: root.charsetWidth
                                height: root.charsetHeight
                                opaque: true
                                projectData: Ez.ProjectData
                                filename: entry ? entry.charset : ""
                                cellIndex: entry ? entry.charsetIndex : 0
                                facing: entry ? entry.facing : 2
                                frame: entry ? entry.frame : 1
                            }
                        }
                        Ez.Label {
                            x: Ez.Metrics.listTextPadding + root.facePart
                            width: parent.width - 2 * Ez.Metrics.listTextPadding - root.facePart
                            anchors.verticalCenter: parent.verticalCenter
                            text: line.text
                            elide: Text.ElideRight
                            font.family: Ez.Metrics.font.family
                            font.pointSize: Ez.Metrics.font.pointSize
                            font.bold: line.chosen
                            color: line.current ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                        }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            // the line under the pointer is the one Return chooses, as in a
                            // menu, once the pointer moves over the lines: not the line a
                            // search, Array Size or the window opening brings under it
                            onPositionChanged: (mouse) => {
                                const point = mapToItem(null, mouse.x, mouse.y)
                                const moved = search.pointer.x >= 0 && (point.x !== search.pointer.x || point.y !== search.pointer.y)
                                search.pointer = point
                                if (moved) {
                                    searchList.currentIndex = found.rowOf(line.row)
                                }
                            }
                            onClicked: root.choose(line.row)
                        }
                    }

                    footer: Item {
                        id: numberLine
                        readonly property bool current: ListView.view !== null && ListView.view.currentIndex < 0
                        visible: searchList.offered !== null
                        width: searchList.width
                        height: visible ? search.rowHeight : 0

                        Rectangle {
                            anchors.fill: parent
                            visible: numberLine.current
                            color: Kirigami.Theme.highlightColor
                        }
                        Ez.Label {
                            objectName: "searchNumber"
                            x: Ez.Metrics.listTextPadding + root.facePart
                            anchors.verticalCenter: parent.verticalCenter
                            text: searchList.offered !== null ? root.unlistedText(searchList.offered) : ""
                            color: numberLine.current ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                        }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onPositionChanged: searchList.currentIndex = -1
                            onClicked: root.chooseUnlisted(searchList.offered)
                        }
                        Loader {
                            active: numberLine.visible && searchList.offered > 0
                            anchors.right: parent.right
                            anchors.rightMargin: Ez.Metrics.listTextPadding
                            anchors.verticalCenter: parent.verticalCenter
                            sourceComponent: unlistedBadge
                        }
                    }

                    Ez.Label {
                        objectName: "searchNothing"
                        anchors.centerIn: parent
                        width: parent.width - 2 * Ez.Metrics.listTextPadding
                        visible: searchList.count === 0 && searchList.offered === null
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: qsTr("No entry matches")
                        color: Ez.Metrics.mutedTextColor
                    }
                }

                RowLayout {
                    visible: root.resizable
                    spacing: Ez.Metrics.columnSpacing
                    Layout.fillWidth: true

                    Ez.Button {
                        objectName: "searchArraySize"
                        text: qsTranslate("DatabaseSplitWidget", "Array Size...")
                        enabled: root.resizedList !== null
                        // the button only: Return stays the entry's
                        focusPolicy: Qt.NoFocus
                        onClicked: root.askArraySize()
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Ez.Label {
                        // the entries of the list (the matches while searching)
                        text: searchField.text.trim() === "" ? qsTr("%n entries", "", root.resizedList ? root.resizedList.count : 0)
                                                             : qsTr("%1 of %n", "", root.resizedList ? root.resizedList.count : 0).arg(searchList.count)
                        color: Ez.Metrics.mutedTextColor
                    }
                }
            }
        }
    }
}
