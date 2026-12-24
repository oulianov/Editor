// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "StateWidget"

import QtQuick

/**
 * What only EasyRPG Player reads of a condition (EasyRpgProperties): the
 * conditions it protects from (listImmuneStates), removed when it comes and
 * not inflicted while it lasts (those of cursed equipment stay).
 */
EasyRpgProperties {
    id: root

    title: qsTr("EasyRPG Properties")
    groups: [
        { title: qsTr("Removes and Prevents"), options: [
            { kind: "bits", tableName: "listImmuneStates", name: "checkImmuneState", key: "easyrpg_immune_states",
              names: root.stateNames, visibleRows: 10,
              toolTip: qsTr("Under this condition, the conditions checked are removed and cannot be inflicted") },
        ] },
    ]
}
