// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * Rows of fields of the command's schema, for the hand-written editors: a
 * label and the controls of a field per row (SchemaField), the fields
 * marked inline on the row of the one before. A row whose rules fail is
 * hidden (the page of another mode), or greyed with its default value
 * (hides: false). A check box or a field without a label takes the whole row.
 * A field of an add-on (its origin, Ez.Origins) has its tag after its label
 * (objectName: the field's and "Tag"), a warning one when the command has
 * a value of it and the game does not run it. Rows all of one add-on
 * alone in a section: its tag on the section instead (tagged: false).
 *
 *   SchemaRows { session: root.session; ids: ["switch", "switchState"] }
 */
GridLayout {
    id: root

    required property Ez.CommandEditSession session
    /** The ids of the fields, in order */
    property var ids: []
    /** A field whose rules fail is hidden, else greyed */
    property bool hides: true
    /** The objectNames of the controls of fields, by id (those its editor gives); else the id */
    property var names: ({})
    /** A row of a field is shown (besides its rules): a function of the field id */
    property var showRow: null
    /**
     * Each row has the tag of its field's add-on; false: the section the
     * rows are alone in has it instead (origin, warns), the fields all of
     * that add-on
     */
    property bool tagged: true
    /** The add-on every field comes from: "" for none, or several */
    readonly property string origin: Ez.SchemaTools.commonOrigin([].concat(...fieldRows.map(row => row.fields)))
    /** The command has a value of that add-on, and the game does not run it (a warning tag) */
    readonly property bool warns: origin !== "" && session.revision >= 0 && !Ez.Origins.available(origin)
                                  && fieldRows.some(row => row.fields.some(field => session.isSet(field.id)))

    readonly property var fieldRows: {
        const list = []
        for (const id of ids) {
            const field = session.schema.field(id)
            if (!field.id) {
                console.warn("SchemaRows: no field", id)
                continue
            }
            if (field.inline && list.length > 0) {
                list[list.length - 1].fields.push(field)
            } else {
                list.push({ field: field, fields: [field],
                            labelled: !!(field.label && field.label.text) && field.kind !== "Check" && field.kind !== "Note" })
            }
        }
        return list
    }

    columns: 2
    rowSpacing: Ez.Metrics.rowSpacing
    columnSpacing: Ez.Metrics.columnSpacing
    Layout.fillWidth: true

    /** Rows whose rules hold, as showRow says, of an add-on offered */
    function rowShown(rules: FieldRules): bool {
        return (!hides || rules.applies) && (!showRow || showRow(rules.fieldId)) && rules.originShown
    }

    Repeater {
        model: root.fieldRows
        delegate: Ez.FormLabel {
            id: label
            required property var modelData
            required property int index
            readonly property FieldRules rules: FieldRules {
                session: root.session
                fieldId: label.modelData.field.id
            }
            text: Ez.SchemaTools.tr(modelData.field.label)
            visible: modelData.labelled && root.rowShown(rules)
            enabled: rules.enabled
            Layout.row: index
            Layout.column: 0
            // its tag after the text
            origin: Ez.SchemaTools.originOf(root.session, modelData.field)
            originWarning: Ez.SchemaTools.warns(root.session, modelData.field, origin)
            originTagged: root.tagged || origin !== root.origin
            originTagName: (root.names[modelData.field.id] ?? modelData.field.id) + "Tag"
        }
    }
    Repeater {
        model: root.fieldRows
        delegate: RowLayout {
            id: controls
            required property var modelData
            required property int index
            readonly property FieldRules rules: FieldRules {
                session: root.session
                fieldId: controls.modelData.field.id
            }
            spacing: Ez.Metrics.columnSpacing
            visible: root.rowShown(rules)
            Layout.row: index
            Layout.column: modelData.labelled ? 1 : 0
            Layout.columnSpan: modelData.labelled ? 1 : 2
            Layout.fillWidth: true

            Repeater {
                model: controls.modelData.fields
                CommandField {
                    required property var modelData
                    required property int index
                    session: root.session
                    fieldId: modelData.id
                    field: modelData
                    name: root.names[modelData.id] ?? modelData.id
                    tagShown: root.tagged || (modelData.origin ?? "") !== root.origin
                    // the first is the row's; the next ones: hidden when their rules fail
                    hides: index > 0
                }
            }
            Item {
                // the controls keep their width, the row reaches the end of the cell
                visible: !controls.modelData.fields.some(one => one.wide)
                Layout.fillWidth: true
            }
        }
    }
}
