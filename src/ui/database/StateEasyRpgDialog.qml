// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "StateWidget"

import QtQuick

/**
 * The EasyRPG Properties of a condition (Edit... on the Hero Status page):
 * what only EasyRPG Player reads: the conditions it protects from
 * (listImmuneStates), removed when it comes and not inflicted while it
 * lasts (those of cursed equipment stay). OK writes them.
 *
 *   Ez.Editor.exec("StateEasyRpgDialog", { entry: page.entry, database: page.database, rpg2k3: page.rpg2k3 }, button)
 */
EasyRpgOptionsDialog {
    id: root

    objectName: "StateEasyRpgDialog"
    preferredWidth: 340

    sections: [
        { title: qsTr("Removes and Prevents"), options: [
            { kind: "bits", tableName: "listImmuneStates", name: "checkImmuneState", key: "easyrpg_immune_states",
              names: root.stateNames, visibleRows: 10,
              toolTip: qsTr("Under this condition, the conditions checked are removed and cannot be inflicted") },
        ] },
    ]
}
