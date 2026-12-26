// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "EasyRpgProperties"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * The section of a page of the database for what only EasyRPG Player reads
 * (liblcf's easyrpg_* fields), in every game (its tag says so): the base of
 * ActorEasyRpgProperties, EnemyEasyRpgProperties... which only say what they
 * show, as data. Each option is a field of the entry as the others of the
 * page: written as it is changed, nothing before.
 *
 *   EasyRpgProperties {
 *       title: qsTr("EasyRPG Properties")
 *       groups: [{ title: qsTr("Defense"), column: 0, options: [
 *           { name: "checkRaiseEvasion", text: qsTr("Raise evasion"), key: "easyrpg_raise_evasion" },
 *           ...
 *
 * The groups are laid out in columns; what is declared in the section is at
 * the top of the first. An option has its key (the field), name (the
 * objectName of its control), text, toolTip, need (why this game does not
 * run it: greyed, the reason as its tooltip; a group can have one too),
 * shown (whether it is; a group too) and kind:
 * - "flag" (by default): a check box
 * - "member": a check box of a list of numbers (member: its number), of
 *   which one is kept at least
 * - "number": a spin box (from, to, suffix). A value with a meaning of its
 *   own (special) is the lowest position, before from, shown as specialText
 *   (above: true: the highest one, after to). A value out of the range is
 *   kept until it is changed
 * - "choice": a combo box (choices: [{ text, value }])
 * - "text": a text the game shows (legend: its placeholders). special: the
 *   text standing for the Player's own, shown as placeholder: an emptied
 *   field goes back to it
 * - "bits": a check box per entry of names (BitTable: tableName, then name
 *   + row)
 * need, shown, specialText and placeholder are functions when they follow
 * the data: the controls are made once.
 *
 * Each has a title of its own: Qt reads the pragma Translator of a file only
 * when a property is a qsTr() by itself, and the texts of the groups are not.
 */
Ez.Section {
    id: root

    /** The page of the entry */
    property DatabaseEntryPage page: null
    /** What is edited: the entry of the page, or the system (a JsonView) */
    property var entry: page ? page.entry : null
    /** The database edited (a JsonView) */
    readonly property var database: page ? page.database : null
    /** The game is made with RPG Maker 2003 */
    readonly property bool rpg2k3: page ? page.rpg2k3 : true
    /** The groups of options: title, column (0, 1...), need, shown and options */
    property var groups: []
    /** What is declared in the section: at the top of the first column */
    default property alias leading: first.data
    /** The widest label of what is declared: the fields of the first column aligned after it */
    property real leadingLabelWidth: 0

    /** A 2003 game with its own battles, not RPG Maker 2000's (System page) */
    readonly property bool battle2k3: rpg2k3 && battle2k.value !== true
    /** What an option of RPG Maker 2003's conditions, classes... needs ("": nothing) */
    readonly property string needRpg2k3: rpg2k3 ? "" : qsTr("Only in RPG Maker 2003 games")
    /** What an option of RPG Maker 2003's battles needs ("": nothing) */
    readonly property string needBattle2k3: battle2k3 ? "" : !rpg2k3 ? needRpg2k3
        : qsTr("Only in the battles of RPG Maker 2003: this game has those of RPG Maker 2000 (Battle system, on the System page)")

    /** The names of the lists of the database */
    readonly property var stateNames: database ? database.list("states") : null
    readonly property var attributeNames: database ? database.list("attributes") : null

    // the options the heroes and the monsters share

    /** Defense: the same for a hero and a monster */
    function defenses() {
        return [
            { name: "checkPreventCritical", text: qsTranslate("ActorWidget", "Prevent critical hits"),
              key: "easyrpg_prevent_critical" },
            { name: "checkRaiseEvasion", text: qsTranslate("ActorWidget", "Raise evasion"), key: "easyrpg_raise_evasion",
              toolTip: qsTr("Attacks hit 25% less often, as with armor that raises the evasion") },
            { name: "checkImmuneAttributeDownshifts", text: qsTranslate("ActorWidget", "Immune to attribute reductions"),
              key: "easyrpg_immune_to_attribute_downshifts",
              toolTip: qsTr("No skill reduces the resistance to attributes") },
        ]
    }
    /** How the actions are chosen: by default (first), RPG Maker's way... */
    function aiChoices(first, attackOnly) {
        const choices = [{ text: first, value: -1 }, { text: qsTr("RPG Maker's"), value: 0 },
                         { text: qsTr("RPG Maker's, without its bugs"), value: 1 }]
        if (attackOnly) {
            choices.push({ text: qsTr("Attacks only"), value: 2 })
        }
        return choices
    }
    /** A part of an option: its value, or what its function gives now */
    function now(part, missing) {
        return typeof part === "function" ? part() : part ?? missing
    }

    /** The widest label before a field in the groups of a column: their fields are aligned after it */
    function labelWidth(column) {
        const labels = Array.from(groups).filter(group => (group.column ?? 0) === column)
            .reduce((options, group) => options.concat(group.options), [])
            .filter(option => option.kind === "number" || option.kind === "choice")
            .map(option => Math.ceil(labelMetrics.advanceWidth(option.text ?? "")) + 1)
        return Math.max(column === 0 ? leadingLabelWidth : 0, ...labels)
    }

    objectName: "groupEasyRpgProperties"
    origin: "player"
    visible: Ez.Origins.databasePlayerOptions

    FontMetrics {
        id: labelMetrics
        font: Ez.Metrics.font
    }
    Ez.JsonField {
        id: battle2k
        source: root.database
        path: "system/easyrpg_use_rpg2k_battle_system"
    }

    RowLayout {
        id: columns

        readonly property int count: Math.max(1, ...root.groups.map(group => (group.column ?? 0) + 1))
        /** The columns as wide as each other in the page, unless their controls need more */
        readonly property real share: root.page && count > 1
            ? (root.page.column.room - 2 * Ez.Metrics.sectionPadding - (count - 1) * spacing) / count : -1
        /** What their controls need: the page scrolls when the window has less */
        readonly property real needed: Array.from(children).filter(child => child instanceof ColumnLayout)
            .reduce((sum, child) => sum + child.implicitWidth, (count - 1) * spacing)

        spacing: 3 * Ez.Metrics.columnSpacing
        Layout.fillWidth: true
        Layout.preferredWidth: needed
        Layout.minimumWidth: needed

        OptionColumn {
            ColumnLayout {
                id: first
                visible: children.length > 0
                spacing: Ez.Metrics.rowSpacing
                Layout.fillWidth: true
            }
            OptionGroups {
                column: 0
            }
        }
        Repeater {
            model: columns.count - 1

            OptionColumn {
                id: column
                required property int index
                OptionGroups {
                    column: column.index + 1
                }
            }
        }
    }

    component OptionColumn: ColumnLayout {
        spacing: 2 * Ez.Metrics.rowSpacing
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: true
        Layout.preferredWidth: columns.share
        Layout.minimumWidth: implicitWidth
    }
    /** The groups of a column */
    component OptionGroups: Repeater {
        id: groups
        required property int column
        model: root.groups.filter(group => (group.column ?? 0) === groups.column)
        OptionGroup {}
    }

    /** A group: its title, then a control per option, after its label when it has one */
    component OptionGroup: ColumnLayout {
        id: group

        required property var modelData

        visible: root.now(modelData.shown, true)
        spacing: Ez.Metrics.sectionTitleGap
        Layout.fillWidth: true

        Ez.Label {
            text: group.modelData.title ?? ""
            visible: text !== ""
            color: Ez.Metrics.mutedTextColor
            font: Ez.Metrics.sectionTitleFont
        }
        Ez.Form {
            Repeater {
                model: group.modelData.options

                Ez.FormLabel {
                    id: label
                    required property var modelData
                    required property int index
                    readonly property string need: root.now(modelData.need, "") || root.now(group.modelData.need, "")
                    text: modelData.text ?? ""
                    enabled: need === ""
                    visible: (modelData.kind === "number" || modelData.kind === "choice") && root.now(modelData.shown, true)
                    Layout.minimumWidth: root.labelWidth(group.modelData.column ?? 0)
                    Layout.row: index
                    Layout.column: 0
                    Ez.OriginTip {
                        toolTip: label.need || label.modelData.toolTip || ""
                    }
                }
            }
            Repeater {
                model: group.modelData.options

                Loader {
                    id: slot
                    required property var modelData
                    required property int index
                    readonly property string kind: modelData.kind ?? "flag"
                    readonly property string need: root.now(modelData.need, "") || root.now(group.modelData.need, "")
                    readonly property bool labelled: kind === "number" || kind === "choice"
                    /** Said by the check box of a member: the last one of its list, which stays */
                    property bool locked: false
                    /** Said by a text: its field is hovered */
                    property bool textHovered: false

                    enabled: need === ""
                    visible: root.now(modelData.shown, true)
                    sourceComponent: kind === "number" ? numberOption : kind === "choice" ? choiceOption
                                   : kind === "text" ? textOption : kind === "bits" ? bitsOption
                                   : kind === "member" ? memberOption : flagOption
                    Layout.row: index
                    Layout.column: labelled ? 1 : 0
                    Layout.columnSpan: labelled ? 1 : 2
                    Layout.fillWidth: kind !== "flag" && kind !== "member"

                    // greyed: why; else what the option does (the tip over the
                    // control only then: it takes the pointer from it)
                    Ez.OriginTip {
                        z: 1
                        visible: toolTip !== ""
                        toolTip: slot.need || (slot.locked ? qsTr("One command at least") : "")
                    }
                    Controls.ToolTip.visible: ((item as Controls.Control)?.hovered || textHovered) && Controls.ToolTip.text !== ""
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    Controls.ToolTip.text: modelData.toolTip ?? ""

                    Component {
                        id: flagOption
                        Ez.CheckBox {
                            objectName: slot.modelData.name
                            text: slot.modelData.text
                            jsonData: root.entry
                            key: slot.modelData.key
                        }
                    }
                    Component {
                        id: memberOption
                        Ez.CheckBox {
                            id: memberCheck
                            readonly property int member: slot.modelData.member
                            readonly property var list: Array.from(members.value ?? []).map(Number)
                            // the last one of the list stays
                            readonly property bool locked: list.length === 1 && list[0] === member
                            objectName: slot.modelData.name
                            text: slot.modelData.text
                            enabled: !locked
                            Binding {
                                target: slot
                                property: "locked"
                                value: memberCheck.locked
                            }
                            Ez.JsonField {
                                id: members
                                source: root.entry
                                path: slot.modelData.key
                            }
                            Binding on checked {
                                value: memberCheck.list.includes(memberCheck.member)
                                restoreMode: Binding.RestoreNone
                            }
                            onToggled: {
                                // in the order of the list, a new one before the larger numbers
                                const changed = list.filter(number => number !== member)
                                if (checked) {
                                    const next = changed.findIndex(number => number > member)
                                    changed.splice(next < 0 ? changed.length : next, 0, member)
                                }
                                members.value = changed
                            }
                        }
                    }
                    Component {
                        id: numberOption
                        Ez.SpinBox {
                            readonly property var option: slot.modelData
                            readonly property bool special: option.special !== undefined
                            readonly property string specialText: root.now(option.specialText, "")
                            readonly property int stored: Number(number.value ?? option.special ?? 0)
                            // a value out of the range stays: the range reaches it
                            readonly property bool ranged: !special || stored !== option.special
                            readonly property int least: ranged ? Math.min(option.from, stored) : option.from
                            readonly property int most: ranged ? Math.max(option.to, stored) : option.to
                            /** The position of the special value */
                            readonly property int place: option.above ? most + 1 : least - 1
                            /** The position of the value of the data */
                            readonly property int position: ranged ? stored : place

                            function show() {
                                value = position
                            }

                            objectName: option.name
                            from: special && !option.above ? place : least
                            to: special && option.above ? place : most
                            suffix: option.suffix ?? ""
                            textFromValue: function(value, locale) {
                                return special && value === place ? specialText : value + suffix
                            }
                            valueFromText: function(text, locale) {
                                return special && text === specialText ? place
                                    : Number.fromLocaleString(locale, text.replace(suffix, "").trim())
                            }
                            Ez.JsonField {
                                id: number
                                source: root.entry
                                path: slot.modelData.key
                            }
                            onValueModified: number.value = special && value === place ? option.special : value
                            // the range of another entry's value may come after it
                            onPositionChanged: show()
                            onFromChanged: show()
                            onToChanged: show()
                            // the spin box writes its text only for a new value
                            onSpecialTextChanged: {
                                if (value === place) {
                                    value = option.above ? place - 1 : place + 1
                                    show()
                                }
                            }
                            Component.onCompleted: show()
                        }
                    }
                    Component {
                        id: choiceOption
                        Ez.ComboBox {
                            objectName: slot.modelData.name
                            model: slot.modelData.choices
                            jsonData: root.entry
                            key: slot.modelData.key
                        }
                    }
                    Component {
                        id: textOption
                        ColumnLayout {
                            id: message
                            readonly property var option: slot.modelData
                            readonly property bool preset: stored.value === option.special
                            spacing: 2
                            Binding {
                                target: slot
                                property: "textHovered"
                                value: line.hovered
                            }
                            Ez.JsonField {
                                id: stored
                                source: root.entry
                                path: slot.modelData.key
                            }
                            Ez.Label {
                                text: [message.option.text, "[" + message.option.legend + "]"].filter(part => part).join(" ")
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                            }
                            // left empty: the Player's own text, greyed
                            Ez.TextField {
                                id: line
                                objectName: message.option.name
                                placeholderText: message.preset ? root.now(message.option.placeholder, "") : ""
                                Binding on text {
                                    value: message.preset ? "" : String(stored.value ?? "")
                                    restoreMode: Binding.RestoreNone
                                }
                                onTextEdited: stored.value = line.text === "" ? message.option.special : line.text
                                Layout.fillWidth: true
                            }
                        }
                    }
                    Component {
                        id: bitsOption
                        BitTable {
                            objectName: slot.modelData.tableName
                            name: slot.modelData.name
                            entry: root.entry
                            key: slot.modelData.key
                            names: slot.modelData.names
                            visibleRows: slot.modelData.visibleRows ?? 6
                            toolTip: slot.modelData.toolTip ? () => slot.modelData.toolTip : null
                        }
                    }
                }
            }
        }
    }
}
