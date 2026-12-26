// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "TerrainWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * A terrain of the database, in RPG Maker 2003's three columns: its name,
 * damage, encounters and how sprites stand on it; the vehicles, its
 * footsteps and its special battles; the background of its battles, a
 * backdrop or two frames. RPG Maker 2000 only has the backdrop: the rest is
 * greyed in its games. Its EasyRPG Properties: TerrainEasyRpgProperties.qml.
 */
DatabaseEntryPage {
    id: root

    /** The background is made of frames (RPG Maker 2003) */
    readonly property bool frame: rpg2k3 && backgroundType.value === 1

    fillWidth: true

    FontMetrics {
        id: metrics
        font: Ez.Metrics.font
    }
    /** The width of the side a special battle favors, the longest one */
    readonly property real sideWidth: Math.ceil(Math.max(metrics.advanceWidth(qsTr("(Party)")),
                                                         metrics.advanceWidth(qsTr("(Enemy)")))) + 1

    /** A special battle: a check box, its chance (greyed while unchecked) and who it favors */
    component SpecialBattle: RowLayout {
        id: battle
        /** The end of the objectNames: "checkInitiative"... */
        property string name
        property alias text: battleCheck.text
        /** The end of its fields: "special_back_party"... */
        property string key
        property alias side: battleSide.text
        spacing: Ez.Metrics.columnSpacing
        Ez.CheckBox {
            id: battleCheck
            objectName: "check" + battle.name
            jsonData: root.entry
            key: "special_flags/" + battle.key
            Layout.fillWidth: true
        }
        Ez.SpinBox {
            objectName: "spin" + battle.name
            jsonData: root.entry
            key: "special_" + battle.key
            from: 0
            to: 100
            suffix: qsTr("%")
            enabled: battleCheck.checked
        }
        Ez.Label {
            id: battleSide
            objectName: "label" + battle.name
            Layout.preferredWidth: root.sideWidth
        }
    }
    /** The scrolling of a frame: a check box and its speed (key + "_speed") */
    component Scroll: RowLayout {
        id: scroll
        /** The end of the objectNames: "checkFrameBackScrollH"... */
        property string name
        property alias text: scrollCheck.text
        property string key
        spacing: Ez.Metrics.columnSpacing
        Ez.CheckBox {
            id: scrollCheck
            objectName: "check" + scroll.name
            jsonData: root.entry
            key: scroll.key
            Layout.fillWidth: true
        }
        Ez.SpinBox {
            objectName: "spin" + scroll.name
            jsonData: root.entry
            key: scroll.key + "_speed"
            from: -8
            to: 8
            enabled: scrollCheck.checked
        }
    }

    RowLayout {
        id: columns
        spacing: Ez.Metrics.sectionSpacing
        Layout.fillWidth: true

        // the name, damage, encounters, sprites and grid
        ColumnLayout {
            spacing: Ez.Metrics.sectionSpacing
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: (root.column.room - 2 * columns.spacing) / 3
            Layout.minimumWidth: implicitWidth

            Ez.Section {
                objectName: "groupName"
                title: qsTr("Name")
                Ez.TextField {
                    objectName: "lineName"
                    jsonData: root.entry
                    key: "name"
                    limit: 16
                    Layout.fillWidth: true
                }
            }
            Ez.Section {
                objectName: "groupDamage"
                title: qsTr("Damage")
                Ez.SpinBox {
                    objectName: "spinDamage"
                    jsonData: root.entry
                    key: "damage"
                    from: -999
                    to: 999
                    // of the maximum HP (its EasyRPG Properties)
                    suffix: damageInPercent.value === true ? qsTr("%") : ""
                    Layout.fillWidth: true
                    Ez.JsonField {
                        id: damageInPercent
                        source: root.entry
                        path: "easyrpg_damage_in_percent"
                    }
                }
            }
            // what only EasyRPG Player reads, in every game (its tag says so)
            TerrainEasyRpgProperties {
                page: root
            }
            Ez.Section {
                objectName: "groupEncounter"
                title: qsTr("Encounter Multiplier")
                Ez.SpinBox {
                    objectName: "spinEncounterRate"
                    jsonData: root.entry
                    key: "encounter_rate"
                    from: 0
                    to: 1000
                    suffix: qsTr("%")
                    Layout.fillWidth: true
                }
            }
            Ez.Section {
                objectName: "groupSpriteDisplay"
                title: qsTr("Sprite Display")
                Ez.RadioGroup {
                    jsonData: root.entry
                    key: "bush_depth"
                    choices: [
                        { name: "radioBushNormal", text: qsTr("Normal") },
                        { name: "radioBushThird", text: qsTr("Obscure Bottom Third") },
                        { name: "radioBushHalf", text: qsTr("Obscure Bottom Half") },
                        { name: "radioBushFull", text: qsTr("Semi-Transparent") },
                    ]
                }
            }
            Ez.Section {
                objectName: "groupGrid"
                title: qsTr("Grid Depth of Field")
                Layout.fillHeight: true
                enabled: root.rpg2k3
                Ez.RadioGroup {
                    jsonData: root.entry
                    key: "grid_location"
                    columns: 2
                    choices: [
                        { name: "radioGridShallow", text: qsTr("Shallow") },
                        { name: "radioGridDeep", text: qsTr("Deep") },
                    ]
                }
            }
        }

        // the vehicles, the footsteps and the special battles
        ColumnLayout {
            spacing: Ez.Metrics.sectionSpacing
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: (root.column.room - 2 * columns.spacing) / 3
            Layout.minimumWidth: implicitWidth

            Ez.Section {
                objectName: "groupVehicles"
                title: qsTr("Vehicle Interaction")
                OptionList {
                    entry: root.entry
                    model: [
                        { name: "checkBoatPass", text: qsTr("Skiff can Pass"), key: "boat_pass" },
                        { name: "checkShipPass", text: qsTr("Ship can Pass"), key: "ship_pass" },
                        { name: "checkAirshipPass", text: qsTr("Airship can Pass"), key: "airship_pass" },
                        { name: "checkAirshipLand", text: qsTr("Airship can Land"), key: "airship_land" },
                    ]
                }
            }
            Ez.Section {
                objectName: "groupSound"
                title: qsTr("Sound Effect")
                enabled: root.rpg2k3
                Ez.AudioField {
                    fieldName: "lineFootstep"
                    jsonData: root.entry
                    key: "footstep"
                }
                Ez.CheckBox {
                    objectName: "checkOnDamageSe"
                    text: qsTr("Play only if Damaged")
                    jsonData: root.entry
                    key: "on_damage_se"
                }
            }
            Ez.Section {
                objectName: "groupSpecialBattle"
                title: qsTr("Special Battle Types")
                Layout.fillHeight: true
                enabled: root.rpg2k3
                SpecialBattle {
                    name: "Initiative"
                    text: qsTr("Initiative")
                    key: "back_party"
                    side: qsTr("(Party)")
                }
                SpecialBattle {
                    name: "BackAttack"
                    text: qsTr("Back Attack")
                    key: "back_enemies"
                    side: qsTr("(Enemy)")
                }
                SpecialBattle {
                    name: "SurroundAttack"
                    text: qsTr("Surround Attack")
                    key: "lateral_party"
                    side: qsTr("(Party)")
                }
                SpecialBattle {
                    name: "PincersAttack"
                    text: qsTr("Pincers Attack")
                    key: "lateral_enemies"
                    side: qsTr("(Enemy)")
                }
            }
        }

        // the background of the battles: a backdrop, or frames (RPG Maker 2003)
        ColumnLayout {
            spacing: Ez.Metrics.sectionSpacing
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: (root.column.room - 2 * columns.spacing) / 3
            Layout.minimumWidth: implicitWidth

            Ez.Section {
                objectName: "groupBackground"
                title: qsTr("Background Association")
                Layout.fillHeight: true

                Ez.JsonField {
                    id: backgroundType
                    source: root.entry
                    path: "background_type"
                }

                Ez.RadioButton {
                    objectName: "radioBackground"
                    text: qsTr("Background")
                    jsonData: root.entry
                    key: "background_type"
                    value: 0
                    enabled: root.rpg2k3
                }
                Ez.FileField {
                    fieldName: "lineBackdrop"
                    buttonName: "toolBackdrop"
                    jsonData: root.entry
                    key: "background_name"
                    folder: "Backdrop"
                    enabled: !root.frame
                }
                Ez.RadioButton {
                    objectName: "radioFrame"
                    text: qsTr("Frame")
                    jsonData: root.entry
                    key: "background_type"
                    value: 1
                    enabled: root.rpg2k3
                }
                Ez.Section {
                    objectName: "groupFrameBack"
                    title: qsTr("Background")
                    enabled: root.frame

                    Ez.FileField {
                        fieldName: "lineFrameBack"
                        buttonName: "toolFrameBack"
                        jsonData: root.entry
                        key: "background_a_name"
                        folder: "Frame"
                        button.text: qsTr("Set")
                    }
                    Scroll {
                        name: "FrameBackScrollH"
                        text: qsTr("Horizontal Scroll")
                        key: "background_a_scrollh"
                    }
                    Scroll {
                        name: "FrameBackScrollV"
                        text: qsTr("Vertical Scroll")
                        key: "background_a_scrollv"
                    }
                }
                Ez.Section {
                    objectName: "groupFrameFore"
                    title: qsTr("Foreground")
                    enabled: root.frame

                    Ez.CheckBox {
                        id: foreground
                        objectName: "checkFrameFore"
                        text: qsTr("Use")
                        jsonData: root.entry
                        key: "background_b"
                    }
                    Ez.FileField {
                        fieldName: "lineFrameFore"
                        buttonName: "toolFrameFore"
                        jsonData: root.entry
                        key: "background_b_name"
                        folder: "Frame"
                        button.text: qsTr("Set")
                        enabled: foreground.checked
                    }
                    Scroll {
                        name: "FrameForeScrollH"
                        text: qsTr("Horizontal Scroll")
                        key: "background_b_scrollh"
                        enabled: foreground.checked
                    }
                    Scroll {
                        name: "FrameForeScrollV"
                        text: qsTr("Vertical Scroll")
                        key: "background_b_scrollv"
                        enabled: foreground.checked
                    }
                }
                Ez.Note {
                    objectName: "labelMapOverride"
                    text: qsTr("* Map Properties can override this setting.")
                }
            }
        }
    }
}
