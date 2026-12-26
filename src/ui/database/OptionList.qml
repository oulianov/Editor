// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.easyrpg.editor as Ez

/**
 * Options of an entry, a check box each, laid out by the section or the
 * grid it is declared in, greyed with it (enabled). model: { name (the objectName), text, key,
 * needs2k3 (RPG Maker 2003's: greyed in a 2000 game) }.
 *
 *   OptionList {
 *       entry: root.entry
 *       model: [{ name: "checkAI", text: qsTr("AI"), key: "auto_battle" }]
 *   }
 */
Repeater {
    id: root

    /** The entry (a JsonView) */
    property var entry: null
    property bool rpg2k3: true

    Ez.CheckBox {
        required property var modelData
        objectName: modelData.name
        text: modelData.text
        jsonData: root.entry
        key: modelData.key
        enabled: root.enabled && (root.rpg2k3 || !modelData.needs2k3)
    }
}
