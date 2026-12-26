// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton

import QtQuick
import org.easyrpg.editor as Ez

/**
 * What the editors made from the schema of a command share (SchemaForm,
 * SchemaRows, SchemaField, CommandRadio): its texts, and the add-ons its
 * fields come from (Ez.Origins).
 */
QtObject {
    /** A text of the schema ({context, text, number}) in the language of the interface */
    function tr(text) {
        if (!text || !text.text) {
            return ""
        }
        const shown = text.context === "" ? text.text : qsTranslate(text.context, text.text)
        return text.number >= 0 ? shown.arg(text.number) : shown
    }

    /** The add-on of a field, else of its item chosen (a list), "" for none */
    function originOf(session, field) {
        const items = field.items ?? []
        if (field.origin || items.length === 0 || session.revision < 0) {
            return field.origin ?? ""
        }
        const value = session.read(field.id)
        return items.find(one => one.value === value)?.origin ?? ""
    }

    /** The command uses what comes from origin (originOf) in the field, and the game does not run it */
    function warns(session, field, origin) {
        return !Ez.Origins.available(origin) && session.revision >= 0 && (!field.origin || session.isSet(field.id))
    }

    /** The add-on all the fields come from, "" for none or several */
    function commonOrigin(fields) {
        const origin = fields[0]?.origin ?? ""
        return fields.every(field => (field.origin ?? "") === origin) ? origin : ""
    }
}
