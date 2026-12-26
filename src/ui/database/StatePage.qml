// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "StateWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * A condition of the database (Hero Status):
 * its name, how long it lasts, its color and priority, what it prevents,
 * how it is resisted and recovered from, its effects on HP and MP, its
 * battle messages (RPG Maker 2000) and the pose of the heroes (RPG Maker
 * 2003). As in RPG Maker, most of the first condition (Death) is fixed.
 * Its EasyRPG Properties: StateEasyRpgProperties.qml.
 */
DatabaseEntryPage {
    id: root

    readonly property int entryId: entry ? entry.num("ID") : 0
    /** The first condition is Death: the game fixes most of it */
    readonly property bool death: entryId === 1
    /** The battle messages: RPG Maker 2000's battles, those of an RPG Maker
     *  2003 game too when it has them (EasyRPG Player's option, System page) */
    readonly property bool has2kMessages: !rpg2k3 || battle2k.value === true

    /** The battler animation of the first hero, whose poses are listed */
    readonly property int firstBattlerId: database && revision >= 0 && database.size("actors") > 0
                                          ? database.num("actors/0/battler_animation") : 0
    // the poses read again when the database changes (a renamed pose...)
    property int revision: 0
    Connections {
        target: root.database
        ignoreUnknownSignals: true
        function onValueChanged(pointer) {
            if (pointer === "" || pointer.startsWith("/actors/0") || pointer.startsWith("/battleranimations")) {
                root.revision++
            }
        }
    }

    /** The 32 poses of RPG Maker 2003, named as the first hero's (the defaults else) */
    readonly property var poseChoices: {
        const defaults = [qsTr("Idle Stance"), qsTr("Right Hand"), qsTr("Left Hand"), qsTr("Skill Use"),
                          qsTr("Dead"), qsTr("Damage"), qsTr("Bad Status"), qsTr("Defending"), qsTr("Walking Left"),
                          qsTr("Walking Right"), qsTr("Victory"), qsTr("Item")]
        const id = firstBattlerId
        const battlers = database ? database.list("battleranimations") : null
        const poses = battlers && id >= 1 && id <= battlers.count ? battlers.list((id - 1) + "/poses") : null
        const choices = []
        for (let i = 0; i < 32; ++i) {
            let name = poses && i < poses.count ? poses.str(i + "/name") : ""
            if (name === "") {
                name = defaults[i] ?? ""
            }
            choices.push({ text: String(i + 1).padStart(2, "0") + ": " + name, value: i })
        }
        // a pose out of the range stays visible
        if (poseOutside) {
            choices.push({ text: qsTr("<%1?>").arg(poseValue + 1), value: poseValue })
        }
        return choices
    }
    readonly property int poseValue: poseField.valid ? Number(poseField.value) : 0
    // the choices change only for a pose out of the range
    readonly property bool poseOutside: poseValue < 0 || poseValue >= 32

    fillWidth: true

    Ez.JsonField {
        id: battle2k
        source: root.database
        path: "system/easyrpg_use_rpg2k_battle_system"
    }
    Ez.JsonField {
        id: poseField
        source: root.entry
        path: "battler_animation_id"
    }

    /** A battle message: its title (with what %S stands for) and its text */
    component Message: Ez.Section {
        id: message
        /** The objectName of the field */
        property string name
        // key (the section's): the field
        /** Its text cannot be changed */
        property bool locked: false
        framed: false
        Ez.TextField {
            objectName: message.name
            jsonData: root.entry
            key: message.key
            enabled: root.has2kMessages && !message.locked
            Layout.fillWidth: true
        }
    }
    /** A number between the words of an effect */
    component Points: Ez.SpinBox {
        jsonData: root.entry
        from: 0
        to: 999
        enabled: !root.death
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.minimumWidth: implicitWidth
    }
    /** What the condition does to the HP or the MP, each turn of a battle and on the map */
    component PointEffects: Ez.Section {
        id: effects
        /** The objectNames of its controls ("HPEffect": spinHPEffectValue...) */
        property string name
        /** Its fields ("hp_change_": hp_change_max...) */
        property string prefix
        /** The objectNames of its two sections */
        property var sections: []
        property string maximumText
        property string unit
        property string everyText
        Layout.fillHeight: true

        Ez.RadioGroup {
            jsonData: root.entry
            key: effects.prefix + "type"
            columns: 3
            enabled: root.rpg2k3 && !root.death
            choices: [
                { name: "radio" + effects.name + "None", text: qsTr("None"), value: 2 },
                { name: "radio" + effects.name + "Recovery", text: qsTr("Recovery"), value: 1 },
                { name: "radio" + effects.name + "Damage", text: qsTr("Damage"), value: 0 },
            ]
        }
        Ez.Section {
            objectName: effects.sections[0]
            title: qsTr("Effect per turn in Battle")
            RowLayout {
                spacing: Ez.Metrics.columnSpacing
                Points {
                    objectName: "spin" + effects.name + "Percentage"
                    key: effects.prefix + "max"
                    to: 100
                    suffix: qsTr(" %")
                }
                Ez.Label {
                    objectName: "label" + effects.name + "Battle_1"
                    text: effects.maximumText
                }
                Points {
                    objectName: "spin" + effects.name + "Value"
                    key: effects.prefix + "val"
                }
                Ez.Label {
                    objectName: "label" + effects.name + "Battle_2"
                    text: effects.unit
                }
            }
        }
        Ez.Section {
            objectName: effects.sections[1]
            title: qsTr("Effect on Field Map")
            RowLayout {
                spacing: Ez.Metrics.columnSpacing
                Points {
                    objectName: "spin" + effects.name + "FieldValue"
                    key: effects.prefix + "map_val"
                }
                Ez.Label {
                    objectName: "label" + effects.name + "Field_1"
                    text: effects.everyText
                }
                Points {
                    objectName: "spin" + effects.name + "FieldSteps"
                    key: effects.prefix + "map_steps"
                }
                Ez.Label {
                    objectName: "label" + effects.name + "Field_2"
                    text: qsTr("steps")
                }
            }
        }
    }

    GridLayout {
        columns: 5
        rowSpacing: Ez.Metrics.sectionSpacing
        columnSpacing: Ez.Metrics.sectionSpacing
        Layout.fillWidth: true

        Ez.Section {
            objectName: "groupBox_257"
            title: qsTr("State Name")
            Layout.row: 0
            Layout.column: 0
            Ez.TextField {
                objectName: "lineName"
                jsonData: root.entry
                key: "name"
                limit: 8
                Layout.fillWidth: true
            }
        }
        Ez.Section {
            objectName: "groupBox_281"
            title: qsTr("Extents of effect")
            Layout.row: 0
            Layout.column: 1
            Ez.ComboBox {
                objectName: "comboExtents"
                jsonData: root.entry
                key: "type"
                model: [{ text: qsTr("Ends after battle"), value: 0 }, { text: qsTr("Persists after battle"), value: 1 }]
                Layout.fillWidth: true
            }
        }
        Ez.Section {
            objectName: "groupBox_282"
            title: qsTr("Color")
            Layout.row: 0
            Layout.column: 2
            Ez.SystemColorComboBox {
                objectName: "comboColor"
                database: root.database
                jsonData: root.entry
                key: "color"
                enabled: !root.death
                Layout.fillWidth: true
            }
        }
        Ez.Section {
            objectName: "groupBox_258"
            title: qsTr("Priority")
            Layout.row: 0
            Layout.column: 3
            Ez.SpinBox {
                objectName: "spinPriority"
                jsonData: root.entry
                key: "priority"
                from: 1
                to: 100
                enabled: !root.death
                Layout.fillWidth: true
            }
        }
        Ez.Section {
            objectName: "groupBox_283"
            title: qsTr("Action restriction")
            Layout.row: 0
            Layout.column: 4
            Ez.ComboBox {
                objectName: "comboRestriction"
                jsonData: root.entry
                key: "restriction"
                model: [{ text: qsTr("No restriction"), value: 0 }, { text: qsTr("No action allowed"), value: 1 },
                        { text: qsTr("Attack enemies randomly"), value: 2 }, { text: qsTr("Attack allies randomly"), value: 3 }]
                enabled: !root.death
                Layout.fillWidth: true
            }
        }

        Ez.Section {
            objectName: "groupBox_284"
            title: qsTr("Hit percentage")
            Layout.row: 1
            Layout.column: 0
            Ez.SpinBox {
                objectName: "spinAccuracy"
                jsonData: root.entry
                key: "reduce_hit_ratio"
                from: 0
                to: 100
                suffix: qsTr(" %")
                enabled: !root.death
                Layout.fillWidth: true
            }
        }
        Ez.Section {
            objectName: "groupBox_285"
            title: qsTr("Additional Effects")
            Layout.row: 1
            Layout.column: 1
            Layout.columnSpan: 4
            Layout.fillHeight: true
            // RPG Maker 2003's
            RowLayout {
                spacing: 2 * Ez.Metrics.columnSpacing
                enabled: root.rpg2k3 && !root.death
                Ez.CheckBox {
                    objectName: "checkEvadeAll"
                    text: qsTr("Evade All Attacks")
                    jsonData: root.entry
                    key: "avoid_attacks"
                    Layout.fillWidth: true
                }
                Ez.CheckBox {
                    objectName: "checkReflectSkills"
                    text: qsTr("Reflect Skills")
                    jsonData: root.entry
                    key: "reflect_magic"
                    Layout.fillWidth: true
                }
                Ez.CheckBox {
                    objectName: "checkNoEquipmentChange"
                    text: qsTr("Equipment cannot be changed")
                    jsonData: root.entry
                    key: "cursed"
                    Layout.fillWidth: true
                }
            }
        }

        Ez.Section {
            objectName: "groupBox_286"
            title: qsTr("Susceptibility")
            Layout.row: 2
            Layout.column: 0
            Layout.fillHeight: true
            // the chance of each resistance rank, A to E
            RankRates {
                entry: root.entry
                name: "spinRate"
                suffix: qsTr(" %")
                Layout.fillWidth: true
            }
        }
        Ez.Section {
            objectName: "groupBox_289"
            title: qsTr("Recovery")
            Layout.row: 2
            Layout.column: 1
            Layout.columnSpan: 3
            Layout.fillHeight: true

            Ez.Section {
                objectName: "groupBox_296"
                title: qsTr("Recovery over time")
                RowLayout {
                    spacing: Ez.Metrics.columnSpacing
                    Ez.Label {
                        objectName: "labelRecoverTurns_1"
                        text: qsTr("State lasts at least")
                    }
                    Ez.SpinBox {
                        enabled: !root.death
                        objectName: "spinRecoverTurns"
                        jsonData: root.entry
                        key: "hold_turn"
                        from: 0
                        to: 99
                        Layout.fillWidth: true
                    }
                    Ez.Label {
                        objectName: "labelRecoverTurns_2"
                        text: qsTr("turns, then")
                    }
                }
                RowLayout {
                    spacing: Ez.Metrics.columnSpacing
                    Ez.SpinBox {
                        enabled: !root.death
                        objectName: "spinRecoverChance"
                        jsonData: root.entry
                        key: "auto_release_prob"
                        from: 0
                        to: 100
                        suffix: qsTr(" %")
                        Layout.fillWidth: true
                    }
                    Ez.Label {
                        objectName: "labelRecoverChance"
                        text: qsTr("chance to recover each turn")
                    }
                }
            }
            Ez.Section {
                objectName: "groupBox_297"
                title: qsTr("Recovery from physical damage")
                RowLayout {
                    spacing: Ez.Metrics.columnSpacing
                    Ez.SpinBox {
                        enabled: !root.death
                        objectName: "spinRecoverDamageChance"
                        jsonData: root.entry
                        key: "release_by_damage"
                        from: 0
                        to: 100
                        suffix: qsTr(" %")
                        Layout.fillWidth: true
                    }
                    Ez.Label {
                        objectName: "labelRecoverDamageChance"
                        text: qsTr("chance to recover after taking a hit")
                    }
                }
            }
        }
        Ez.Section {
            objectName: "groupBox_288"
            title: qsTr("Base Stat Alteration")
            Layout.row: 2
            Layout.column: 4
            Layout.fillHeight: true

            Ez.RadioGroup {
                jsonData: root.entry
                key: "affect_type"
                enabled: root.rpg2k3 && !root.death
                choices: [
                    { name: "radioStatAlterationNone", text: qsTr("None"), value: 2 },
                    { name: "radioStatAlterationHalf", text: qsTr("Half"), value: 0 },
                    { name: "radioStatAlterationDouble", text: qsTr("Double"), value: 1 },
                ]
            }
            OptionList {
                entry: root.entry
                enabled: !root.death
                model: [
                    { name: "checkStatAffectAttack", text: qsTr("Attack"), key: "affect_attack" },
                    { name: "checkStatAffectDefense", text: qsTr("Defense"), key: "affect_defense" },
                    { name: "checkStatAffectIntelligence", text: qsTr("Intelligence"), key: "affect_spirit" },
                    { name: "checkStatAffectAgility", text: qsTr("Agility"), key: "affect_agility" },
                ]
            }
        }

        Ez.Section {
            objectName: "groupBox_298"
            title: qsTr("Battle Messages")
            Layout.row: 3
            Layout.column: 0
            Layout.rowSpan: 2
            Layout.fillHeight: true

            Message {
                objectName: "groupBox_299"
                title: qsTr("Infliction (Actor)") + " [" + qsTr("%S = Hero") + "]"
                name: "lineMessageInflictionActor"
                key: "message_actor"
            }
            Message {
                objectName: "groupBox_300"
                title: qsTr("Infliction (Enemy)") + " [" + qsTr("%S = Monster") + "]"
                name: "lineMessageInflictionEnemy"
                key: "message_enemy"
            }
            Message {
                objectName: "groupBox_301"
                title: qsTr("Already affected") + " [" + qsTr("%S = Target") + "]"
                name: "lineMessageAlreadyAffected"
                key: "message_already"
                locked: root.death
            }
            Message {
                objectName: "groupBox_302"
                title: qsTr("Per turn message") + " [" + qsTr("%S = Target") + "]"
                name: "lineMessagePerTurn"
                key: "message_affected"
                locked: root.death
            }
            Message {
                objectName: "groupBox_303"
                title: qsTr("Recovery") + " [" + qsTr("%S = Target") + "]"
                name: "lineMessageRecovery"
                key: "message_recovery"
            }
        }
        Ez.Section {
            objectName: "groupBox_287"
            title: qsTr("Prevent the following Skills from being invoked")
            Layout.row: 3
            Layout.column: 1
            Layout.columnSpan: 3
            Layout.fillHeight: true

            Ez.Form {
                Ez.CheckBox {
                    enabled: !root.death
                    objectName: "checkRestrictAttackInfluence"
                    text: qsTr("Skills with Attack Influence of at least")
                    jsonData: root.entry
                    key: "restrict_skill"
                }
                Ez.SpinBox {
                    enabled: !root.death
                    objectName: "spinRestrictAttackInfluence"
                    jsonData: root.entry
                    key: "restrict_skill_level"
                    from: 0
                    to: 10
                    Layout.fillWidth: true
                }
                Ez.CheckBox {
                    enabled: !root.death
                    objectName: "checkRestrictIntellectInfluence"
                    text: qsTr("Skills with Intellect Influence of at least")
                    jsonData: root.entry
                    key: "restrict_magic"
                }
                Ez.SpinBox {
                    enabled: !root.death
                    objectName: "spinRestrictIntellectInfluence"
                    jsonData: root.entry
                    key: "restrict_magic_level"
                    from: 0
                    to: 10
                    Layout.fillWidth: true
                }
            }
        }
        Ez.Section {
            objectName: "groupBox_304"
            title: qsTr("Animation")
            Layout.row: 3
            Layout.column: 4
            Layout.fillHeight: true

            // the pose of the heroes under the condition (RPG Maker 2003)
            Ez.ComboBox {
                objectName: "comboBattlerPose"
                jsonData: root.entry
                key: "battler_animation_id"
                model: root.poseChoices
                enabled: root.rpg2k3 && !root.death
                Layout.fillWidth: true
            }
            BattlerView {
                objectName: "labelBattlerPose"
                database: root.database
                battler: root.firstBattlerId
                pose: poseField.valid ? Number(poseField.value) : 0
                Layout.alignment: Qt.AlignHCenter
            }
        }

        PointEffects {
            objectName: "groupBox_290"
            title: qsTr("HP effects")
            name: "HPEffect"
            prefix: "hp_change_"
            sections: ["groupBox_291", "groupBox_292"]
            maximumText: qsTr("of maximum HP +")
            unit: qsTr("HP")
            everyText: qsTr("HP every")
            Layout.row: 4
            Layout.column: 1
            Layout.columnSpan: 2
        }
        PointEffects {
            objectName: "groupBox_293"
            title: qsTr("MP effects")
            name: "MPEffect"
            prefix: "sp_change_"
            sections: ["groupBox_294", "groupBox_295"]
            maximumText: qsTr("of maximum MP +")
            unit: qsTr("MP")
            everyText: qsTr("MP every")
            Layout.row: 4
            Layout.column: 3
            Layout.columnSpan: 2
        }

        // what only EasyRPG Player reads, in every game (its tag says so)
        StateEasyRpgProperties {
            page: root
            Layout.row: 5
            Layout.column: 0
        }
    }
}
