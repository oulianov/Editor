// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import org.easyrpg.editor as Ez

/**
 * The rules of a field of the command's schema (by its id) as they stand:
 * read again on every change of the command.
 *
 *   readonly property FieldRules rules: FieldRules { session: root.session; fieldId: "troop" }
 */
QtObject {
    id: root

    required property Ez.CommandEditSession session
    required property string fieldId
    readonly property int revision: session.revision
    /** Its rules show it (the session's isVisible): the field is the command's */
    readonly property bool applies: revision < 0 ? false : session.isVisible(fieldId)
    /** It applies and can be changed */
    readonly property bool enabled: revision < 0 ? false : applies && session.isEnabled(fieldId)
    /** It is offered: of an add-on the game does not run, hidden unless the
     *  command has a value of it (Editor Settings: the session's originShown) */
    readonly property bool originShown: revision < 0 ? false : session.originShown(fieldId)
}
