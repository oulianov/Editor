// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * Numbers of an entry, a row each: a label and a spin box as wide as the
 * others. fields: { name (the objectName of the spin box), text, key, from,
 * to, suffix, label (the objectName of the label) }.
 *
 *   AmountForm {
 *       entry: root.entry
 *       fields: [{ name: "spinHp", text: qsTr("Additional HP"), key: "recover_hp", from: 0, to: 9999 }]
 *   }
 */
Ez.Form {
    id: root

    /** The entry (a JsonView) */
    property var entry: null
    property var fields: []
    /** The labels at least this wide: the forms of a column aligned with each other */
    property real labelWidth: 0
    /** What the labels need */
    readonly property real labelsNeed: Math.ceil(Math.max(0, ...fields.map(field => metrics.advanceWidth(field.text)))) + 1

    FontMetrics {
        id: metrics
        font: Ez.Metrics.font
    }

    Repeater {
        model: root.fields
        Ez.FormLabel {
            required property var modelData
            required property int index
            objectName: modelData.label ?? ""
            text: modelData.text
            Layout.row: index
            Layout.column: 0
            Layout.minimumWidth: Math.max(root.labelWidth, root.labelsNeed)
        }
    }
    Repeater {
        model: root.fields
        Ez.SpinBox {
            required property var modelData
            required property int index
            objectName: modelData.name
            jsonData: root.entry
            key: modelData.key
            from: modelData.from
            to: modelData.to
            suffix: modelData.suffix ?? ""
            Layout.row: index
            Layout.column: 1
            Layout.fillWidth: true
        }
    }
}
