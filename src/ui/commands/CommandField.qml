// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick

/**
 * The control of one field of the command's schema in a hand-written
 * editor (SchemaField), by its id, following the rules of the field: greyed
 * with its default value when they fail (or hidden: hides), greyed when it
 * cannot be changed. One of an add-on the game does not run is hidden when
 * the Editor Settings say so, unless the command has a value of it
 * (the session's originShown).
 *
 *   CommandField { session: root.session; fieldId: "troop"; name: "encounterTroop" }
 */
SchemaField {
    id: root

    required property string fieldId
    /** Hidden when its rules fail, else greyed */
    property bool hides: false
    readonly property FieldRules rules: FieldRules {
        session: root.session
        fieldId: root.fieldId
    }

    field: session.schema.field(fieldId)
    bound: rules.applies
    visible: (!hides || rules.applies) && rules.originShown
    enabled: rules.enabled
}
