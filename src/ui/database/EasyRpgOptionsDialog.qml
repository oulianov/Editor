// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "EasyRpgOptionsDialog"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * A window of options only EasyRPG Player reads (liblcf's easyrpg_*
 * fields): the base of ActorEasyRpgDialog, EnemyEasyRpgDialog...
 * SystemEasyRpgDialog, which only say what they show, as data. The options
 * are edited on a copy; OK writes those that changed, nothing else (a value
 * out of the range of its field is kept until it is changed). Defaults
 * (pushDefaults) puts back the values of a game that sets none.
 *
 *   EasyRpgOptionsDialog {
 *       sections: [{ title: qsTr("Defense"), column: 0, options: [
 *           { name: "checkRaiseEvasion", text: qsTr("Raise evasion"), key: "easyrpg_raise_evasion" },
 *           ...
 *
 * An option has its key (the field), name (the objectName of its control),
 * text, toolTip, need (why this game does not run it: greyed, the reason as
 * its tooltip; a section can have one too), shown (a function of the values:
 * whether it is) and kind:
 * - "flag" (by default): a check box; fallback: true when it is on by default
 * - "member": a check box of a list of numbers (member: its number), of
 *   which one is kept at least; fallback: the list by default
 * - "number": a spin box (from, to, suffix; fallback: its default, 0). A
 *   value with a meaning of its own (special, the default unless there is a
 *   fallback) is the lowest position, before from, shown as specialText
 *   (above: true: the highest one, after to)
 * - "choice": a combo box (choices: [{ text, value }]; fallback: -1)
 * - "text": a text the game shows (legend: its placeholders). special: the
 *   text standing for the Player's own, shown as placeholder: an emptied
 *   field goes back to it
 * - "bits": a check box per entry of names (BitTable: tableName, then name
 *   + row)
 */
Ez.DialogWindow {
    id: root

    /** What is edited: a hero, a monster... or the system (a JsonView) */
    property var entry: null
    /** The database edited (a JsonView) */
    property var database: null
    /** The game is made with RPG Maker 2003 */
    property bool rpg2k3: true
    /** The sections: title, column (0, 1), need and options */
    property var sections: []

    /** A 2003 game with its own battles, not RPG Maker 2000's (System page) */
    readonly property bool battle2k3: rpg2k3 && !(database && database.boolean("system/easyrpg_use_rpg2k_battle_system"))
    /** What an option of RPG Maker 2003's conditions, classes... needs ("": nothing) */
    readonly property string needRpg2k3: rpg2k3 ? "" : qsTr("Only in RPG Maker 2003 games")
    /** What an option of RPG Maker 2003's battles needs ("": nothing) */
    readonly property string needBattle2k3: battle2k3 ? "" : !rpg2k3 ? needRpg2k3
        : qsTr("Only in the battles of RPG Maker 2003: this game has those of RPG Maker 2000 (Battle system, on the System page)")

    readonly property var options: [].concat(...sections.map(section => section.options))
    /** The values as they were */
    readonly property var original: read()
    /** The values shown (written on OK) */
    property var values: original

    /** The value of a game that does not set the option */
    function fallback(option) {
        if (option.fallback !== undefined) {
            return option.fallback
        }
        switch (option.kind ?? "flag") {
        case "flag": return false
        case "bits": return []
        case "choice": return -1
        }
        return option.special ?? 0
    }
    function read() {
        const all = {}
        for (const option of options) {
            switch (entry ? option.kind ?? "flag" : "") {
            case "flag":
                all[option.key] = entry.boolean(option.key)
                break
            case "number":
            case "choice":
                all[option.key] = entry.num(option.key)
                break
            case "text":
                all[option.key] = entry.str(option.key)
                break
            case "member":
                all[option.key] = Array.from(entry.value(option.key) ?? []).map(Number)
                break
            case "bits":
                all[option.key] = Array.from(entry.value(option.key) ?? []).map(Boolean)
                break
            default:
                all[option.key] = fallback(option)
            }
        }
        return all
    }
    function setValue(key, value) {
        const changed = Object.assign({}, values)
        changed[key] = value
        values = changed
    }
    function restoreDefaults() {
        const all = {}
        for (const option of options) {
            all[option.key] = fallback(option)
        }
        values = all
        bits.valueChanged("")
    }
    /** A value as it is written: a bit array up to its last entry checked, as RPG Maker */
    function written(value) {
        if (!Array.isArray(value) || typeof value[0] !== "boolean") {
            return value
        }
        return value.slice(0, value.lastIndexOf(true) + 1)
    }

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

    title: qsTranslate("ActorWidget", "EasyRPG Properties")

    onAccepting: (check) => {
        if (!entry) {
            return
        }
        const changed = Object.keys(values).filter(
            key => JSON.stringify(written(values[key])) !== JSON.stringify(written(original[key])))
        if (changed.length === 0) {
            return
        }
        entry.beginBatch()
        for (const key of changed) {
            entry.set(key, written(values[key]))
        }
        entry.endBatch()
    }

    buttons: [
        Ez.DialogButton {
            objectName: "pushDefaults"
            text: qsTr("Defaults")
            Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ResetRole
            onClicked: root.restoreDefaults()
        }
    ]

    /** The bit arrays of the copy, as BitTable reads and writes those of an entry */
    QtObject {
        id: bits

        signal valueChanged(string pointer)

        function bit(key, row, missing) {
            const all = root.values[key] ?? []
            return row < all.length ? all[row] : missing
        }
        function setBit(key, row, on, missing) {
            const all = (root.values[key] ?? []).slice()
            while (all.length <= row) {
                all.push(missing)
            }
            all[row] = on
            root.setValue(key, all)
            valueChanged("/" + key)
        }
    }

    RowLayout {
        spacing: Ez.Metrics.sectionSpacing
        Layout.fillWidth: true
        Layout.fillHeight: true

        Repeater {
            model: root.sections.some(section => section.column === 1) ? 2 : 1

            ColumnLayout {
                id: column

                required property int index

                spacing: Ez.Metrics.sectionSpacing
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: true
                Layout.fillHeight: true

                Repeater {
                    model: root.sections.filter(section => (section.column ?? 0) === column.index)
                    OptionSection {}
                }
                // the sections at the top
                Item {
                    Layout.fillHeight: true
                }
            }
        }
    }

    /** A section: a control per option, after its label when it has one */
    component OptionSection: Ez.Section {
        id: section

        required property var modelData

        title: modelData.title
        origin: "player"
        // its lists take the height left
        Layout.fillHeight: modelData.options.some(option => option.kind === "bits")

        Ez.Form {
            Layout.fillHeight: true

            Repeater {
                model: section.modelData.options

                Ez.FormLabel {
                    id: label
                    required property var modelData
                    required property int index
                    readonly property string need: modelData.need || section.modelData.need || ""
                    text: modelData.text ?? ""
                    enabled: need === ""
                    visible: (modelData.kind === "number" || modelData.kind === "choice")
                             && (!modelData.shown || modelData.shown(root.values))
                    Layout.row: index
                    Layout.column: 0
                    Ez.OriginTip {
                        toolTip: label.need || label.modelData.toolTip || ""
                    }
                }
            }
            Repeater {
                model: section.modelData.options

                Loader {
                    id: slot
                    required property var modelData
                    required property int index
                    readonly property string kind: modelData.kind ?? "flag"
                    readonly property string need: modelData.need || section.modelData.need || ""
                    readonly property bool labelled: kind === "number" || kind === "choice"

                    enabled: need === ""
                    visible: !modelData.shown || modelData.shown(root.values)
                    sourceComponent: kind === "number" ? numberOption : kind === "choice" ? choiceOption
                                   : kind === "text" ? textOption : kind === "bits" ? bitsOption : flagOption
                    Layout.row: index
                    Layout.column: labelled ? 1 : 0
                    Layout.columnSpan: labelled ? 1 : 2
                    Layout.fillWidth: kind !== "flag" && kind !== "member"
                    Layout.fillHeight: kind === "bits"

                    // greyed: why; else what the option does (the tip over the
                    // control only then: it takes the pointer from it)
                    Ez.OriginTip {
                        z: 1
                        visible: toolTip !== ""
                        toolTip: slot.need || (slot.item && slot.item.locked ? qsTr("One command at least") : "")
                    }
                    Controls.ToolTip.visible: !!item && item.hovered === true && Controls.ToolTip.text !== ""
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    Controls.ToolTip.text: modelData.toolTip ?? ""

                    Component {
                        id: flagOption
                        Ez.CheckBox {
                            readonly property var option: slot.modelData
                            readonly property bool member: option.member !== undefined
                            readonly property var value: root.values[option.key]
                            // the last one of a list stays
                            readonly property bool locked: member && checked && value.length === 1
                            objectName: option.name
                            text: option.text
                            enabled: !locked
                            Binding on checked {
                                value: root.values[slot.modelData.key] instanceof Array
                                       ? root.values[slot.modelData.key].includes(slot.modelData.member)
                                       : !!root.values[slot.modelData.key]
                                restoreMode: Binding.RestoreNone
                            }
                            onToggled: {
                                if (!member) {
                                    root.setValue(option.key, checked)
                                    return
                                }
                                // in the order of the list, a new one before the larger numbers
                                const list = value.filter(number => number !== option.member)
                                if (checked) {
                                    const next = list.findIndex(number => number > option.member)
                                    list.splice(next < 0 ? list.length : next, 0, option.member)
                                }
                                root.setValue(option.key, list)
                            }
                        }
                    }
                    Component {
                        id: numberOption
                        Ez.SpinBox {
                            id: number
                            readonly property var option: slot.modelData
                            readonly property bool special: option.special !== undefined
                            readonly property int stored: root.original[option.key] ?? 0
                            // a value out of the range stays: the range reaches it
                            readonly property bool outside: !special || stored !== option.special
                            readonly property int lowest: outside ? Math.min(option.from, stored) : option.from
                            readonly property int highest: outside ? Math.max(option.to, stored) : option.to
                            /** The position of the special value */
                            readonly property int place: option.above ? highest + 1 : lowest - 1
                            objectName: option.name
                            from: special && !option.above ? place : lowest
                            to: special && option.above ? place : highest
                            suffix: option.suffix ?? ""
                            Binding on value {
                                value: {
                                    const shown = root.values[number.option.key] ?? 0
                                    return number.special && shown === number.option.special ? number.place : shown
                                }
                                restoreMode: Binding.RestoreNone
                            }
                            textFromValue: function(value, locale) {
                                return special && value === place ? option.specialText : value + suffix
                            }
                            valueFromText: function(text, locale) {
                                return special && text === option.specialText ? place
                                    : Number.fromLocaleString(locale, text.replace(suffix, "").trim())
                            }
                            onValueModified: root.setValue(option.key, special && value === place ? option.special : value)
                        }
                    }
                    Component {
                        id: choiceOption
                        Ez.ComboBox {
                            id: choice
                            objectName: slot.modelData.name
                            model: slot.modelData.choices
                            Binding on currentIndex {
                                value: slot.modelData.choices.findIndex(entry => entry.value === root.values[slot.modelData.key])
                                restoreMode: Binding.RestoreNone
                            }
                            onActivated: root.setValue(slot.modelData.key, currentValue)
                        }
                    }
                    Component {
                        id: textOption
                        ColumnLayout {
                            id: message
                            readonly property var option: slot.modelData
                            readonly property string value: root.values[option.key] ?? ""
                            readonly property bool hovered: field.hovered
                            spacing: 2
                            Ez.Label {
                                text: message.option.text + (message.option.legend ? " [" + message.option.legend + "]" : "")
                                font: Ez.Metrics.font
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            // left empty: the Player's own text, greyed
                            Ez.TextField {
                                id: field
                                objectName: message.option.name
                                placeholderText: message.value === message.option.special ? message.option.placeholder : ""
                                Binding on text {
                                    value: message.value === message.option.special ? "" : message.value
                                    restoreMode: Binding.RestoreNone
                                }
                                onTextEdited: root.setValue(message.option.key, text === "" ? message.option.special : text)
                                Layout.fillWidth: true
                            }
                        }
                    }
                    Component {
                        id: bitsOption
                        BitTable {
                            objectName: slot.modelData.tableName
                            name: slot.modelData.name
                            entry: bits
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
