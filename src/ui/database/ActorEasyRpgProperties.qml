// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ActorWidget"

import QtQuick

/**
 * What only EasyRPG Player reads of a hero (EasyRpgProperties): its defense
 * (checkPreventCritical...), the actions chosen for it by the AI
 * (comboActorAi) and its unarmed attacks: their options, hit rate
 * (spinUnarmedHit, -1: RPG Maker's 90%), attributes and conditions.
 */
EasyRpgProperties {
    id: root

    title: qsTr("EasyRPG Properties")
    groups: [
        { title: qsTr("Defense"), options: root.defenses() },
        { title: qsTr("Automatic Battle"), options: [
            { kind: "choice", name: "comboActorAi", text: qsTr("Actions"), key: "easyrpg_actorai",
              choices: root.aiChoices(qsTr("As on the System page"), true),
              toolTip: qsTr("How the actions are chosen for the hero: with the AI option, or Auto in battle") },
        ] },
        { title: qsTr("Unarmed Attacks"), column: 1, options: [
            { name: "checkIgnoreEvasion", text: qsTr("Ignore evasion"), key: "easyrpg_ignore_evasion" },
            { name: "checkDualAttack", text: qsTr("Attack twice"), key: "easyrpg_dual_attack" },
            { name: "checkAttackAll", text: qsTr("Attack all enemies"), key: "easyrpg_attack_all" },
            { kind: "number", name: "spinUnarmedHit", text: qsTr("Hit rate"), key: "easyrpg_unarmed_hit",
              from: 0, to: 100, suffix: qsTr("%"), special: -1, specialText: qsTr("Default (90%)") },
        ] },
        { title: qsTr("Attributes of the Unarmed Attacks"), column: 2, options: [
            { kind: "bits", tableName: "listUnarmedAttributes", name: "checkUnarmedAttribute",
              key: "easyrpg_unarmed_attribute_set", names: root.attributeNames, visibleRows: 5 },
        ] },
        { title: qsTr("Conditions of the Unarmed Attacks"), column: 3, options: [
            { kind: "number", name: "spinUnarmedStateChance", text: qsTr("Probability"), key: "easyrpg_unarmed_state_chance",
              from: 0, to: 100, suffix: qsTr("%"), toolTip: qsTr("The chance to inflict each condition checked below") },
            { kind: "bits", tableName: "listUnarmedStates", name: "checkUnarmedState",
              key: "easyrpg_unarmed_state_set", names: root.stateNames, visibleRows: 5 },
        ] },
    ]
}
