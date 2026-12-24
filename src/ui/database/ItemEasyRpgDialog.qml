// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ItemWidget"

import QtQuick

/**
 * The EasyRPG Properties of an item (Edit... on the Items page): what only
 * EasyRPG Player reads: how many the party can carry (spinMaxCount, -1: as
 * the other items) and its message when used in battle (lineUsingMessage).
 * OK writes them.
 *
 *   Ez.Editor.exec("ItemEasyRpgDialog", { entry: page.entry, database: page.database, rpg2k3: page.rpg2k3 }, button)
 */
EasyRpgOptionsDialog {
    id: root

    /** The limit of the items without their own (System page) */
    readonly property int limit: {
        const count = database ? database.num("system/easyrpg_max_item_count") : -1
        return count === -1 ? 99 : count
    }
    /** The message of the items without their own (Vocabulary), else their name */
    readonly property string defaultMessage: {
        if (battle2k3) {
            const term = database ? database.str("terms/easyrpg_battle2k3_item") : "default_term"
            return term === "default_term" ? "%O" : term
        }
        // RPG Maker 2000's: the names before it, unless it places them
        const term = database ? database.str("terms/use_item") : ""
        return term.includes("%") ? term : "%S %O" + term
    }

    objectName: "ItemEasyRpgDialog"
    preferredWidth: 340

    sections: [
        { title: qsTr("Inventory"), options: [
            // a saved game holds up to 255 of an item
            { kind: "number", name: "spinMaxCount", text: qsTr("Most the party can carry"), key: "easyrpg_max_count",
              from: 1, to: 255, special: -1, specialText: qsTr("Default (%1)").arg(root.limit) },
        ] },
        { title: qsTr("Message Shown When Used"), options: [
            { kind: "text", name: "lineUsingMessage", text: qsTr("In battle"), key: "easyrpg_using_message",
              legend: qsTr("%S = User, %O = Item"), special: "default_message", placeholder: root.defaultMessage,
              toolTip: qsTr("Empty: the message of the Vocabulary") },
        ] },
    ]
}
