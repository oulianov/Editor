// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "SystemWidget"

import QtQuick
import org.easyrpg.editor as Ez

/**
 * The other options of the game only EasyRPG Player reads (More Options...
 * on the System page): the limits of the heroes, monsters, damage and
 * variables, each the engine's unless it is set (spinMaxLevel, -1...; the
 * variables 0), the commands of the party in battle (checkCommandFight...),
 * how the actions are chosen (comboDefaultActorAi, comboDefaultEnemyAi) and
 * the messages of RPG Maker 2000's battles. OK writes them.
 *
 *   Ez.Editor.exec("SystemEasyRpgDialog", { entry: page.system, database: page.database, rpg2k3: page.rpg2k3 }, button)
 */
EasyRpgOptionsDialog {
    id: root

    /** A limit left to the engine: its value */
    function engine(value2k, value2k3) {
        return qsTr("Default (%1)").arg(rpg2k3 ? value2k3 : value2k)
    }
    /** A limit: 1 and more, the engine's before */
    function limit(name, text, key, to, value2k, value2k3, toolTip) {
        return { kind: "number", name: name, text: text, key: key, from: 1, to: to, special: -1,
                 specialText: value2k === 0 ? qsTr("None") : engine(value2k, value2k3), toolTip: toolTip ?? "" }
    }
    /** A command of the party: its number, as the Player's */
    function command(name, text, member, toolTip) {
        return { kind: "member", name: name, text: text, key: "easyrpg_battle_options", member: member,
                 fallback: [0, 1, 2], toolTip: toolTip ?? "" }
    }
    /** The Maniac Patch (not in its RPG Maker mode, 2) lets the variables take any 32-bit number */
    readonly property bool allNumbers: Ez.Game.maniac && Ez.Game.patches.Maniac !== 2

    objectName: "SystemEasyRpgDialog"
    title: qsTr("EasyRPG Player")

    sections: [
        { title: qsTr("Highest Values of the Heroes"), options: [
            limit("spinMaxLevel", qsTr("Level"), "easyrpg_max_level", 999, 50, 99,
                  qsTr("Above the engine's, the Characters page lets the heroes reach it: only EasyRPG Player then reads their statistics")),
            limit("spinMaxActorHp", qsTr("HP"), "easyrpg_max_actor_hp", 9999999, 999, 9999),
            limit("spinMaxActorSp", qsTr("MP"), "easyrpg_max_actor_sp", 9999999, 999, 999),
            limit("spinMaxExp", qsTr("Experience"), "easyrpg_max_exp", 999999999, 999999, 9999999),
            limit("spinMaxItemCount", qsTr("Items of a kind"), "easyrpg_max_item_count", 255, 99, 99,
                  qsTr("Each item can have its own, in its EasyRPG Properties")),
        ] },
        { title: qsTr("Highest Values of the Monsters"), options: [
            limit("spinMaxEnemyHp", qsTr("HP"), "easyrpg_max_enemy_hp", 9999999, 0, 0),
            limit("spinMaxEnemySp", qsTr("MP"), "easyrpg_max_enemy_sp", 9999999, 0, 0),
        ] },
        { title: qsTr("Highest Values in Battle"), options: [
            limit("spinMaxDamage", qsTr("Damage"), "easyrpg_max_damage", 9999999, 999, 9999,
                  qsTr("Of one hit, and healed by one skill")),
            limit("spinMaxStatBase", qsTr("Statistics"), "easyrpg_max_stat_base_value", 99999, 999, 999,
                  qsTr("Attack, defense, intelligence and agility, equipment included")),
            limit("spinMaxStatBattle", qsTr("Changed statistics"), "easyrpg_max_stat_battle_value", 99999, 9999, 9999,
                  qsTr("The same, once skills and conditions change them")),
        ] },
        { title: qsTr("Variables"), column: 1, options: [
            // 0: the engine's
            { kind: "number", name: "spinVariableMin", text: qsTr("Lowest"), key: "easyrpg_variable_min_value",
              from: -2147483648, to: -1, special: 0, above: true,
              specialText: root.allNumbers ? qsTr("Default (%1)").arg("-2147483648") : root.engine(-999999, -9999999) },
            { kind: "number", name: "spinVariableMax", text: qsTr("Highest"), key: "easyrpg_variable_max_value",
              from: 1, to: 2147483647, special: 0,
              specialText: root.allNumbers ? qsTr("Default (%1)").arg(2147483647) : root.engine(999999, 9999999) },
        ] },
        { title: qsTr("Commands of the Party"), column: 1, options: [
            command("checkCommandFight", qsTr("Fight"), 0),
            command("checkCommandAuto", qsTr("Auto"), 1),
            command("checkCommandEscape", qsTr("Escape"), 2),
            command("checkCommandWin", qsTr("Win"), 3, qsTr("Kills the monsters: to test the game. Shown as Win, in English")),
            command("checkCommandLose", qsTr("Lose"), 4, qsTr("Loses the battle: to test the game. Shown as Lose, in English")),
        ],
          // RPG Maker 2003's Traditional battles show no commands of the party
          need: root.battle2k3 && root.database && root.database.num("battlecommands/battle_type") === 0
                ? qsTr("The Traditional battles have none: only the Alternative and Gauge ones (Battle Screen page) and those of RPG Maker 2000")
                : "" },
        { title: qsTr("Choice of the Actions"), column: 1, options: [
            { kind: "choice", name: "comboDefaultActorAi", text: qsTr("Heroes"), key: "easyrpg_default_actorai",
              choices: root.aiChoices(qsTr("Default"), true),
              toolTip: qsTr("How the actions of the heroes are chosen in automatic battle. Default: RPG Maker's, unless EasyRPG Player is started with --autobattle-algo") },
            { kind: "choice", name: "comboDefaultEnemyAi", text: qsTr("Monsters"), key: "easyrpg_default_enemyai",
              choices: root.aiChoices(qsTr("Default"), false),
              toolTip: qsTr("How the monsters choose among their actions. Default: RPG Maker's, unless EasyRPG Player is started with --enemyai-algo") },
        ] },
        { title: qsTr("RPG Maker 2000 Battles"), column: 1, options: [
            { name: "checkRpg2keStrings", text: qsTr("Names placed in the messages (%S, %O...)"),
              key: "easyrpg_battle_use_rpg2ke_strings",
              toolTip: qsTr("The battle messages place the names with %S, %O, %V and %U, as RPG Maker 2000 1.61. Off: the names come first"),
              need: root.needRpg2k3 || (root.battle2k3 ? qsTr("Only with the battles of RPG Maker 2000 (Battle system, on the System page)") : "") },
        ] },
    ]
}
