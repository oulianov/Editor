// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "SkillWidget"

import QtQuick
import org.easyrpg.editor as Ez

/**
 * What only EasyRPG Player reads of a skill (EasyRpgProperties): the HP it
 * costs, the conditions of its user it ignores, its message in RPG Maker
 * 2003's battles and, for a normal skill, its hit rates for the conditions
 * and attributes, its critical hits, and what RPG Maker's skills do not have
 * (rows, absorbed statistics...).
 */
EasyRpgProperties {
    id: root

    readonly property int type: Number(typeField.value ?? 0)
    /** The subset types of RPG Maker 2003 are normal skills */
    readonly property bool normal: type === 0 || type >= 4
    /** What an option of the skills on enemies needs ("": nothing) */
    readonly property string needEnemies: Number(scopeField.value ?? 0) >= 2 ? qsTr("Only for skills on enemies") : ""
    /** The message of the skills without their own (Vocabulary), else their name */
    readonly property string defaultMessage: {
        const text = String(term.value ?? "default_term")
        return text === "default_term" ? "%U" : text
    }

    Ez.JsonField {
        id: typeField
        source: root.entry
        path: "type"
    }
    Ez.JsonField {
        id: scopeField
        source: root.entry
        path: "scope"
    }
    Ez.JsonField {
        id: hpType
        source: root.entry
        path: "easyrpg_hp_type"
    }
    Ez.JsonField {
        id: term
        source: root.database
        path: "terms/easyrpg_battle2k3_skill"
    }

    title: qsTr("EasyRPG Properties")
    groups: [
        { title: qsTr("HP Consumed"), options: [
            { kind: "choice", name: "comboHpType", text: qsTr("Unit"), key: "easyrpg_hp_type",
              choices: [{ text: qsTr("Number"), value: 0 }, { text: qsTr("% of Max HP"), value: 1 }], need: () => root.needRpg2k3 },
            { kind: "number", name: "spinHpCost", text: qsTr("HP"), key: "easyrpg_hp_cost", from: 0, to: 9999,
              shown: () => !root.rpg2k3 || hpType.value !== 1,
              toolTip: qsTr("Besides the MP. The skill cannot be used when it would take the last HP; the lists of skills show only the MP") },
            { kind: "number", name: "spinHpPercent", text: qsTr("HP"), key: "easyrpg_hp_percent", from: 0, to: 100, suffix: "%",
              shown: () => root.rpg2k3 && hpType.value === 1,
              toolTip: qsTr("Besides the MP. The skill cannot be used when it would take the last HP; the lists of skills show only the MP") },
        ] },
        { title: qsTr("Conditions of the User"), options: [
            { name: "checkIgnoreRestrictSkill", text: qsTr("Usable whatever its attack influence"),
              key: "easyrpg_ignore_restrict_skill",
              toolTip: qsTr("Not blocked by the conditions that prevent the skills with an attack influence") },
            { name: "checkIgnoreRestrictMagic", text: qsTr("Usable whatever its intelligence influence"),
              key: "easyrpg_ignore_restrict_magic",
              toolTip: qsTr("Not blocked by the conditions that prevent the skills with an intelligence influence") },
        ] },
        { title: qsTr("Using Message in RPG Maker 2003 Battles"), options: [
            { kind: "text", name: "lineBattle2k3Message", key: "easyrpg_battle2k3_message",
              legend: qsTr("%S = User, %O = Target, %U = Skill"), special: "default_message", placeholder: () => root.defaultMessage,
              need: () => root.needBattle2k3,
              toolTip: qsTr("Shown at the top when the skill is used. Empty: the message of the Vocabulary, else the skill's name") },
        ] },
        // of a normal skill
        { title: qsTr("Success Rate"), column: 1, shown: () => root.normal, options: [
            { kind: "number", name: "spinStateHit", text: qsTr("Conditions"), key: "easyrpg_state_hit",
              from: 0, to: 100, suffix: "%", special: -1, specialText: qsTr("As the skill"),
              toolTip: qsTr("The chance to inflict or remove each condition, apart from the skill's success rate") },
            { kind: "number", name: "spinAttributeHit", text: qsTr("Resistances"), key: "easyrpg_attribute_hit",
              from: 0, to: 100, suffix: "%", special: -1, specialText: qsTr("As the skill"),
              toolTip: qsTr("The chance to change the resistance to each attribute, apart from the skill's success rate") },
            { kind: "number", name: "spinCriticalHit", text: qsTr("Critical hits"), key: "easyrpg_critical_hit_chance",
              from: 0, to: 100, suffix: "%", special: -1, specialText: qsTr("As the user's attacks"),
              toolTip: qsTr("The chance of a critical hit (three times the damage); RPG Maker's skills have none"),
              need: () => root.needEnemies },
        ] },
        { title: qsTr("Effect"), column: 2, shown: () => root.normal, options: [
            { name: "checkStatAbsorbing", text: qsTr("Absorb the statistics too"), key: "easyrpg_enable_stat_absorbing",
              toolTip: qsTr("With Absorb: the attack, defense, intelligence and agility taken go to the user, not only the HP and MP"),
              need: () => root.needEnemies },
            { name: "checkIgnoreReflect", text: qsTr("Cannot be reflected"), key: "easyrpg_ignore_reflect",
              toolTip: qsTr("The conditions that reflect skills let it through"), need: () => root.needRpg2k3 || root.needEnemies },
            { name: "checkAffectedByEvadeAll", text: qsTr("Can be evaded as an attack"),
              key: "easyrpg_affected_by_evade_all_physical_attacks",
              toolTip: qsTr("Misses the targets whose condition evades all attacks"), need: () => root.needRpg2k3 || root.needEnemies },
            { name: "checkAffectedByRows", text: qsTr("Rows change its effect"), key: "easyrpg_affected_by_row_modifiers",
              toolTip: qsTr("Stronger from the front row, weaker on heroes in the back row, as an attack"), need: () => root.needBattle2k3 },
        ] },
    ]
}
