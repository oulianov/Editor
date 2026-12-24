// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "TerrainWidget"

import QtQuick

/**
 * What only EasyRPG Player reads of a terrain (EasyRpgProperties): how its
 * damage counts (checkDamageInPercent, checkDamageCanKill).
 */
EasyRpgProperties {
    title: qsTr("EasyRPG Properties")
    groups: [
        { options: [
            { name: "checkDamageInPercent", text: qsTr("Damage in percent of the maximum HP"), key: "easyrpg_damage_in_percent",
              toolTip: qsTr("Each step takes this part of the hero's maximum HP, 1 HP at least (or gives it back, when negative)") },
            { name: "checkDamageCanKill", text: qsTr("Damage can kill the heroes"), key: "easyrpg_damage_can_kill",
              toolTip: qsTr("Else it leaves them 1 HP. The whole party dead: Game Over") },
        ] },
    ]
}
