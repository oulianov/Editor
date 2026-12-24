// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ItemWidget"

import QtQuick
import org.easyrpg.editor as Ez

/**
 * What only EasyRPG Player reads of an item (EasyRpgProperties): how many the
 * party can carry (spinMaxCount, -1: as the other items) and its message when
 * used in battle (lineUsingMessage).
 */
EasyRpgProperties {
    id: root

    /** The limit of the items without their own (System page) */
    readonly property int limit: {
        const count = Number(maxCount.value ?? -1)
        return count === -1 ? 99 : count
    }
    /** The message of the items without their own (Vocabulary), else their name */
    readonly property string defaultMessage: {
        if (battle2k3) {
            const text = String(term2k3.value ?? "default_term")
            return text === "default_term" ? "%O" : text
        }
        // RPG Maker 2000's: the names before it, unless it places them
        const text = String(term2k.value ?? "")
        return text.includes("%") ? text : "%S %O" + text
    }

    Ez.JsonField {
        id: maxCount
        source: root.database
        path: "system/easyrpg_max_item_count"
    }
    Ez.JsonField {
        id: term2k3
        source: root.database
        path: "terms/easyrpg_battle2k3_item"
    }
    Ez.JsonField {
        id: term2k
        source: root.database
        path: "terms/use_item"
    }

    title: qsTr("EasyRPG Properties")
    groups: [
        { options: [
            // a saved game holds up to 255 of an item
            { kind: "number", name: "spinMaxCount", text: qsTr("Most the party can carry"), key: "easyrpg_max_count",
              from: 1, to: 255, special: -1, specialText: () => qsTr("Default (%1)").arg(root.limit) },
            { kind: "text", name: "lineUsingMessage", text: qsTr("Battle message"), key: "easyrpg_using_message",
              legend: qsTr("%S = User, %O = Item"), special: "default_message", placeholder: () => root.defaultMessage,
              toolTip: qsTr("Empty: the message of the Vocabulary") },
        ] },
    ]
}
