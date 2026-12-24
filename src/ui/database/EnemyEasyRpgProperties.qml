// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "EnemyWidget"

import QtQuick
import org.easyrpg.editor as Ez

/**
 * What only EasyRPG Player reads of a monster (EasyRpgProperties): its
 * defense (checkPreventCritical..., checkSuperGuard), how it chooses its
 * actions (comboEnemyAi) and its normal attacks: their options, hit rate
 * (spinHit, -1: RPG Maker's), attributes and conditions.
 */
EasyRpgProperties {
    id: root

    Ez.JsonField {
        id: miss
        source: root.entry
        path: "miss"
    }

    title: qsTr("EasyRPG Properties")
    groups: [
        { title: qsTranslate("ActorWidget", "Defense"), options: root.defenses().concat([
            { name: "checkSuperGuard", text: qsTr("Strong defense"), key: "easyrpg_super_guard",
              toolTip: qsTr("Defending leaves a quarter of the damage instead of half") },
        ]) },
        { title: qsTr("Behavior"), options: [
            { kind: "choice", name: "comboEnemyAi", text: qsTr("Actions"), key: "easyrpg_enemyai",
              choices: root.aiChoices(qsTr("As on the System page"), false),
              toolTip: qsTr("How the monster chooses among the actions of its behavior") },
        ] },
        { title: qsTr("Normal Attacks"), column: 1, options: [
            { name: "checkIgnoreEvasion", text: qsTranslate("ActorWidget", "Ignore evasion"), key: "easyrpg_ignore_evasion" },
            { name: "checkAttackAll", text: qsTr("Attack all heroes"), key: "easyrpg_attack_all" },
            { kind: "number", name: "spinHit", text: qsTranslate("ActorWidget", "Hit rate"), key: "easyrpg_hit",
              from: 0, to: 100, suffix: qsTr("%"), special: -1,
              // Attacks often Miss: RPG Maker's lower rate
              specialText: () => qsTr("Default (%1%)").arg(miss.value === true ? 70 : 90) },
        ] },
        { title: qsTr("Attributes of the Normal Attacks"), column: 2, options: [
            { kind: "bits", tableName: "listAttackAttributes", name: "checkAttackAttribute",
              key: "easyrpg_attribute_set", names: root.attributeNames, visibleRows: 5 },
        ] },
        { title: qsTr("Conditions of the Normal Attacks"), column: 3, options: [
            { kind: "number", name: "spinStateChance", text: qsTr("Probability"), key: "easyrpg_state_chance",
              from: 0, to: 100, suffix: qsTr("%"),
              toolTip: qsTranslate("ActorWidget", "The chance to inflict each condition checked below") },
            { kind: "bits", tableName: "listAttackStates", name: "checkAttackState",
              key: "easyrpg_state_set", names: root.stateNames, visibleRows: 5 },
        ] },
    ]
}
