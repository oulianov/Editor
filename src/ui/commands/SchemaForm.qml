// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * The editor of a command made from its schema (CommandSchema, through
 * session.schema): its sections, each a form of a label and the controls of
 * a field per row (SchemaField). The radio buttons of a mode carry on their
 * line the value of the mode ("Constant: [5]", "By Variable: [V0001]"), as
 * RPG Maker does.
 *
 * The rules of the fields grey what does not apply (its default shown, not
 * written), or hide it in the editors of the Maniac Patch.
 *
 * A field or an option of an add-on (its origin: the Maniac Patch, RPG
 * Maker 2003's commands in a 2000 game, Ez.Origins) has its tag after its
 * label or text; while the game does not run it, it is greyed, its tooltip
 * saying what the game needs, or hidden (Editor Settings: Ez.Origins.shown,
 * the session's originShown). One the command already uses stays as it
 * is, its tag a warning one. The tags are named after their field ("idTag", an
 * option's "id" and value and "Tag"), their text the letter ("M", "M!").
 *
 * The controls are named after the fields (objectName: the id), a radio
 * button after its field and its value ("target1").
 */
ColumnLayout {
    id: root

    required property Ez.CommandEditSession session
    readonly property string title: Ez.SchemaTools.tr(session.schema.title)
    /** The sections shown, by index (a column of a hand-written editor); null: all */
    property var only: null
    /** The objectNames of the controls of fields, by id (those a hand-written editor gives); else the id */
    property var names: ({})

    /** The items of the Maniac Patch: hidden in other games unless the command has them (else greyed, with their tag) */
    property bool hideManiacItems: false
    /** The fields not shown, by id (a hand-written editor shows them its way) */
    property var hides: []

    function nameOf(id) {
        return names[id] ?? id
    }
    /** The objectName of the radio button of an item: names[id + value], else the field's + value */
    function radioName(field, item) {
        return names[field.id + item.value] ?? nameOf(field.id) + item.value
    }
    /** An item hidden: of the Maniac Patch in another game, not the command's */
    function itemHidden(field, item) {
        if (!item || session.read(field.id) === item.value) {
            return false
        }
        // of an add-on the game does not run, not offered (Editor Settings)
        return (hideManiacItems && item.maniac && !session.maniac) || !Ez.Origins.shown(item.origin ?? "")
    }
    /** An item of a row of radio buttons shown: of the engine, or the command's */
    function itemShown(field, item) {
        return (!item.kept || session.read(field.id) === item.value) && !itemHidden(field, item)
    }

    /** The text of a radio button of a choice (the pages of the keyboard: in the game's encoding) */
    function itemText(field, item) {
        if (field.kind === "CharacterSet") {
            const page = session.characterSets.find(one => one.value === item.value)
            return Ez.SchemaTools.tr(page ? page.text : item.text)
        }
        return Ez.SchemaTools.tr(item.text)
    }

    /** A sample beside the fields of its section (RPG Maker's sample of a flash) */
    function isSide(field) {
        return field.kind === "Sample" && field.link === "flash"
    }

    /** The only row of a section, its label the title of the section: the title is enough
     *  (a label with the tag of an add-on stays) */
    function repeatsTitle(section, field) {
        return section.rows.length === 1 && Ez.SchemaTools.tr(field.label) === Ez.SchemaTools.tr(section.title)
                && !field.origin && !(field.items ?? []).some(item => item.origin)
    }

    /** The cells of a section's grid: a label and its controls per row (or one cell over both columns) */
    function cellsOf(section) {
        const cells = []
        for (const row of section.rows) {
            if (hides.includes(row.field.id) || isSide(row.field)) {
                continue
            }
            const field = row.field
            const options = row.options ?? []
            const labelled = !!(field.label && field.label.text) && field.kind !== "Check" && field.kind !== "Note"
                              && !repeatsTitle(section, field)
            // (the options of the Maniac Patch only in its games)
            if (field.radio && options.some(option => option.inline.length > 0 && (!option.item.maniac || !hideManiacItems || session.maniac)
                                                && Ez.Origins.shown(option.item.origin ?? ""))) {
                // a radio button per line, the values of its mode after it
                for (const option of options) {
                    cells.push({ type: "radio", field: field, item: option.item, fields: option.inline, option: true, span: 1 })
                    cells.push({ type: "controls", field: field, item: option.item, fields: option.inline, option: true, span: 1 })
                }
                if (row.inline.length > 0) {
                    cells.push({ type: "controls", field: field, fields: row.inline, option: false, span: 2 })
                }
            } else if (field.radio) {
                if (labelled) {
                    cells.push({ type: "label", field: field, fields: [], option: false, span: 1 })
                }
                cells.push({ type: "radios", field: field, fields: row.inline, option: false, span: labelled ? 1 : 2 })
            } else if (labelled) {
                cells.push({ type: "label", field: field, fields: [], option: false, span: 1 })
                cells.push({ type: "controls", field: field, fields: [field].concat(row.inline), option: false, span: 1 })
            } else {
                cells.push({ type: "controls", field: field, fields: [field].concat(row.inline), option: false, span: 2 })
            }
        }
        return cells
    }

    spacing: Ez.Metrics.sectionSpacing
    Layout.fillWidth: true
    // the sections at the top, the buttons right under them
    Layout.fillHeight: false
    Layout.alignment: Qt.AlignTop

    /** The sections shown, in rows of columns: one marked beside begins a
     *  column at the right of the one before it, one marked below goes under
     *  it in its column */
    readonly property var sectionRows: {
        const shown = only ? session.schema.sections.filter((section, index) => only.includes(index)) : session.schema.sections
        const rows = []
        for (const section of shown) {
            const row = rows[rows.length - 1]
            if (section.beside && row) {
                row.push([section])
            } else if (section.below && row) {
                row[row.length - 1].push(section)
            } else {
                rows.push([[section]])
            }
        }
        return rows
    }
    /** One of the fields of a section is shown */
    function sectionShown(section) {
        return session.revision < 0 ? false : section.rows.some(row => session.isShown(row.field.id))
    }
    /** A row as wide as its text: a note, a check box, radio buttons one under the other */
    function isNarrow(row) {
        return row.field.kind === "Note" || ((row.field.kind === "Check" || (row.field.radio && row.field.columns === 1))
                                             && row.inline.length === 0)
    }

    Repeater {
        model: root.sectionRows

        delegate: RowLayout {
            id: sectionRow

            required property var modelData
            /** Columns side by side: the width of the widest for each, so that a
             *  value shown (a longer name, another radio button chosen) does not
             *  move the line between them */
            readonly property real share: {
                let widest = 0
                for (const child of children) {
                    if (child.visible && child.isColumn && !child.narrow) {
                        widest = Math.max(widest, child.implicitWidth)
                    }
                }
                return widest
            }

            visible: modelData.some(column => column.some(one => root.sectionShown(one)))
            spacing: Ez.Metrics.sectionSpacing
            Layout.fillWidth: true

        Repeater {
            model: sectionRow.modelData

        delegate: ColumnLayout {
            id: column

            required property var modelData
            readonly property bool isColumn: true
            /** Only a list (the layers of Zoom, the options to choose from): as
             *  wide as it, the columns beside take the rest */
            readonly property bool narrow: modelData.every(one => one.rows.every(row => root.isNarrow(row)))
            /** Side by side: the last section shown of each column ends at the bottom of the highest one */
            readonly property int lastShown: {
                let last = -1
                modelData.forEach((one, index) => {
                    if (root.sectionShown(one)) {
                        last = index
                    }
                })
                return sectionRow.modelData.length > 1 ? last : -1
            }

            visible: modelData.some(one => root.sectionShown(one))
            spacing: Ez.Metrics.sectionSpacing
            // (lists alone share the width: no wider column takes it)
            Layout.fillWidth: !narrow || sectionRow.modelData.length === 1 || sectionRow.share === 0
            // side by side: the same width, their tops aligned
            Layout.preferredWidth: sectionRow.modelData.length > 1 && !narrow ? sectionRow.share : -1
            Layout.fillHeight: sectionRow.modelData.length > 1
            Layout.alignment: Qt.AlignTop

        Repeater {
            model: column.modelData

        delegate: ColumnLayout {
            id: section

            required property var modelData
            required property int index
            readonly property string title: Ez.SchemaTools.tr(modelData.title)
            /** The add-on all its fields come from: its tag on its title, none on them ("" for none, or several) */
            readonly property string origin: {
                if (title === "") {
                    return ""
                }
                const fields = []
                for (const row of modelData.rows) {
                    fields.push(row.field, ...(row.inline ?? []))
                    for (const option of row.options ?? []) {
                        fields.push(...option.inline)
                    }
                }
                return Ez.SchemaTools.commonOrigin(fields)
            }
            /** The command has a value of that add-on, and the game does not run it */
            readonly property bool originWarning: origin !== "" && root.session.revision >= 0 && !Ez.Origins.available(origin)
                                                  && modelData.rows.some(row => root.session.isSet(row.field.id))

            visible: root.sectionShown(modelData)
            spacing: 0
            Layout.fillWidth: true
            Layout.fillHeight: index === column.lastShown

            Ez.Section {
                id: box
                Layout.fillHeight: section.index === column.lastShown
                visible: section.title !== ""
                title: section.title
                origin: section.origin
                originWarning: section.originWarning
            }

            RowLayout {
                id: content
                // in the frame of the section, else on its own
                parent: section.title !== "" ? box.body : section
                spacing: Ez.Metrics.sectionSpacing
                Layout.fillWidth: true

                // the sample at the left of the fields
                Repeater {
                    model: section.modelData.rows.filter(row => root.isSide(row.field))
                    SchemaField {
                        required property var modelData
                        session: root.session
                        field: modelData.field
                        enabled: root.session.revision < 0 ? false : root.session.isEnabled(modelData.field.id)
                        Layout.alignment: Qt.AlignTop
                    }
                }

            GridLayout {
                id: grid
                columns: 2
                rowSpacing: Ez.Metrics.rowSpacing
                columnSpacing: Ez.Metrics.columnSpacing
                Layout.fillWidth: true

                Repeater {
                    model: root.cellsOf(section.modelData)

                    delegate: Loader {
                        id: cell

                        required property var modelData
                        readonly property var field: modelData.field
                        // the rules, read again on every change
                        readonly property int revision: root.session.revision
                        readonly property bool fieldShown: revision < 0 ? false : root.session.isShown(field.id)
                        readonly property FieldRules rules: FieldRules {
                            session: root.session
                            fieldId: cell.field.id
                        }

                        visible: fieldShown && (revision < 0 || !root.itemHidden(field, modelData.item))
                        // the controls of the fields hidden (the other modes, operands...) made once shown
                        active: visible
                        enabled: rules.enabled
                        Layout.columnSpan: modelData.span
                        Layout.fillWidth: modelData.type === "controls" || modelData.type === "radios"
                        Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                        sourceComponent: modelData.type === "label" ? label
                                       : modelData.type === "radio" ? radio
                                       : modelData.type === "radios" ? radios : controls

                        Component {
                            id: label
                            Ez.FormLabel {
                                text: Ez.SchemaTools.tr(cell.field.label)
                                // the items of radio buttons have their own
                                origin: cell.field.radio ? cell.field.origin ?? "" : Ez.SchemaTools.originOf(root.session, cell.field)
                                originWarning: Ez.SchemaTools.warns(root.session, cell.field, origin)
                                originTagged: origin !== section.origin
                                originTagName: root.nameOf(cell.field.id) + "Tag"
                            }
                        }

                        Component {
                            id: radio
                            Ez.RadioButton {
                                readonly property var item: cell.modelData.item
                                origin: item.origin ?? ""
                                originTagged: origin !== section.origin
                                objectName: root.radioName(cell.field, item)
                                // "Constant:", the value after it
                                text: root.itemText(cell.field, item) + (cell.modelData.fields.length > 0 ? ":" : "")
                                enabled: Ez.Origins.available(origin)
                                jsonData: root.session
                                key: cell.rules.applies ? cell.field.path : "/defaults/" + cell.field.id
                                value: item.value
                            }
                        }

                        Component {
                            id: radios
                            RowLayout {
                                spacing: 2 * Ez.Metrics.columnSpacing
                                // on one line; in columns, top to bottom; four directions as a cross (RPG Maker's)
                                GridLayout {
                                    id: radioGrid
                                    // the values of the items shown: their places follow
                                    readonly property var shownValues: cell.revision < 0 ? []
                                        : cell.field.items.filter(item => root.itemShown(cell.field, item)).map(item => item.value)
                                    // the items of the Maniac Patch shown: its columns
                                    readonly property int columnCount: cell.field.maniacColumns > 0
                                                                       && cell.field.items.some(item => item.maniac && shownValues.includes(item.value))
                                                                       ? cell.field.maniacColumns : cell.field.columns
                                    readonly property int lines: columnCount > 0 ? Math.ceil(shownValues.length / columnCount) : 1
                                    rowSpacing: cell.field.cross ? 0 : Ez.Metrics.rowSpacing
                                    columnSpacing: cell.field.cross ? 0 : 2 * Ez.Metrics.columnSpacing
                                Repeater {
                                    model: cell.field.items
                                    Ez.RadioButton {
                                        required property var modelData
                                        required property int index
                                        origin: modelData.origin ?? ""
                                        originTagged: origin !== section.origin
                                        readonly property int place: Math.max(0, radioGrid.shownValues.indexOf(modelData.value))
                                        // the cross: Up, Left, Right, Down
                                        Layout.row: cell.field.cross ? [0, 1, 1, 2][index] ?? 0 : place % radioGrid.lines
                                        Layout.column: cell.field.cross ? [1, 0, 2, 1][index] ?? 0 : Math.floor(place / radioGrid.lines)
                                        objectName: root.radioName(cell.field, modelData)
                                        text: root.itemText(cell.field, modelData)
                                        visible: cell.revision < 0 ? false : root.itemShown(cell.field, modelData)
                                        enabled: Ez.Origins.available(origin)
                                        jsonData: root.session
                                        key: cell.rules.applies ? cell.field.path : "/defaults/" + cell.field.id
                                        value: modelData.value
                                    }
                                }
                                }
                                Repeater {
                                    model: cell.modelData.fields
                                    CommandField {
                                        required property var modelData
                                        session: root.session
                                        fieldId: modelData.id
                                        field: modelData
                                        name: root.nameOf(modelData.id)
                                        tagShown: section.origin === "" || (modelData.origin ?? "") !== section.origin
                                        hides: true
                                    }
                                }
                                Item {
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        Component {
                            id: controls
                            RowLayout {
                                spacing: Ez.Metrics.columnSpacing
                                Repeater {
                                    model: cell.modelData.fields
                                    CommandField {
                                        required property var modelData
                                        required property int index
                                        session: root.session
                                        fieldId: modelData.id
                                        field: modelData
                                        name: root.nameOf(modelData.id)
                                        tagShown: section.origin === "" || (modelData.origin ?? "") !== section.origin
                                        // the first is the row's (its cell shows and greys it); the
                                        // next ones: the value of a mode, hidden when another mode
                                        // shows its own in its place, greyed on the line of its radio
                                        // button not chosen. In the editors that hide what does not
                                        // apply (Maniac Patch, EasyRPG Player), the values of a radio
                                        // button's line that depend on other fields too show when those hold
                                        visible: ((index === 0 && !cell.modelData.option)
                                                  || (cell.modelData.option && (!root.session.schema.hides || cell.revision < 0
                                                                                || root.session.holdsExcept(modelData.id, cell.field.id)))
                                                  || rules.applies)
                                                 && rules.originShown
                                    }
                                }
                                Item {
                                    // the controls keep their width, the row reaches the end of the cell
                                    visible: !cell.modelData.fields.some(one => one.wide)
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }
            }
            }
        }
        }
        }
        }
        }
    }

    // a command of an add-on the game does not run: what the game does with
    // it (RPG Maker 2003's in a 2000 game: kept, not editable)
    RowLayout {
        visible: !root.only && !Ez.Origins.available(root.session.schema.origin)
        spacing: Ez.Metrics.columnSpacing
        Ez.OriginTag {
            origin: root.session.schema.origin
            warning: true
        }
        Ez.Note {
            objectName: "commandWarning"
            text: Ez.Origins.warning(root.session.schema.origin)
            Layout.fillWidth: true
        }
    }
}
