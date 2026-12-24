// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "TerrainWidget"

import QtQuick

/**
 * The EasyRPG Properties of a terrain (Edit... on the Terrain page): what
 * only EasyRPG Player reads: how its damage counts (checkDamageInPercent,
 * checkDamageCanKill). OK writes them.
 *
 *   Ez.Editor.exec("TerrainEasyRpgDialog", { entry: page.entry, database: page.database, rpg2k3: page.rpg2k3 }, button)
 */
EasyRpgOptionsDialog {
    objectName: "TerrainEasyRpgDialog"
    preferredWidth: 340

    sections: [
        { title: qsTr("Damage"), options: [
            { name: "checkDamageInPercent", text: qsTr("In percent of the maximum HP"), key: "easyrpg_damage_in_percent",
              toolTip: qsTr("Each step takes this part of the hero's maximum HP, 1 HP at least (or gives it back, when negative)") },
            { name: "checkDamageCanKill", text: qsTr("Can kill the heroes"), key: "easyrpg_damage_can_kill",
              toolTip: qsTr("Else it leaves them 1 HP. The whole party dead: Game Over") },
        ] },
    ]
}
