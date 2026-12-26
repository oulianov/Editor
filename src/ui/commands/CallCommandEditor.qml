// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ManiacCommandWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * Call Command (Maniac Patch): the command called, by its code or its name,
 * its text, where its parameters come from (the fields of its schema), then
 * its parameters written in the command, as EasyRPG Player reads them:
 *
 * - values: their count in parameter 3, the values from parameter 5, the
 *   mode of each (a constant, a variable, a pointer) in a nibble, four per
 *   parameter from the one parameter 2 names (here: after the values). Each
 *   has the name of that parameter in the command called, and what a
 *   constant means there ("Center"), when its schema tells
 *   (CallCommandLink);
 * - expressions: from parameter 5, one after the other. They are typed one
 *   per line (the session's extra "expressions"): OK writes them
 *   (CommandEditorRegistry), or shows the error of one.
 *
 * Load Copied Command fills it from a command copied in a list; Convert to
 * Command closes the window and writes the command called in its place (the
 * session's extra "convert"), when all its values are constants.
 */
ColumnLayout {
    id: root

    required property Ez.CommandEditSession session
    readonly property string title: qsTranslate("EventCommandPalette", "Call Command")
    readonly property int revision: session.revision
    readonly property int given: revision < 0 ? 0 : session.read("firstMode")
    // not more than there are (a count too large, of another program)
    readonly property int count: revision < 0 || given !== 3 ? 0 : Math.max(0, Math.min(parameter(3), session.size("/parameters") - 5))
    readonly property int modesAt: revision < 0 ? 5 : parameter(2)

    readonly property int codeMode: revision < 0 ? 0 : session.read("codeMode")
    readonly property int code: revision < 0 ? 0 : session.read("code")
    readonly property int textMode: revision < 0 ? 0 : session.read("textMode")
    /** What each value is in the command called: {name, meaning, details} */
    readonly property var names: link.parameters

    readonly property var modes: [{ value: 0, text: qsTr("Constant") },
                                  { value: 1, text: qsTr("Variable") },
                                  { value: 2, text: qsTr("Variable pointer") }]

    function parameter(index) {
        return Number(session.value("/parameters/" + index) ?? 0)
    }
    /** The values written in the command: {mode, value} */
    function values() {
        const list = []
        const modesAt = parameter(2)
        for (let i = 0; i < count; ++i) {
            const modes = parameter(modesAt + Math.floor(i / 4))
            list.push({ mode: (modes >>> (4 * (i % 4))) & 15, value: parameter(5 + i) })
        }
        return list
    }
    /** The values from parameter 5, their modes after them */
    function writeValues(list) {
        const parameters = [parameter(0), parameter(1), 5 + list.length, list.length, parameter(4)]
        for (const one of list) {
            parameters.push(one.value)
        }
        for (let i = 0; i < list.length; i += 4) {
            let modes = 0
            for (let k = 0; k < 4 && i + k < list.length; ++k) {
                modes |= (list[i + k].mode & 15) << (4 * k)
            }
            parameters.push(modes)
        }
        session.set("/parameters", parameters)
    }
    function addValue() {
        const list = values()
        list.push({ mode: 0, value: 0 })
        scroll.toEnd = true
        writeValues(list)
    }
    function removeValue(index) {
        const list = values()
        list.splice(index, 1)
        writeValues(list)
    }

    /** OK, writing the command called instead (applyEdit of CommandEditorRegistry) */
    function convert() {
        const window = root.Window.window as Ez.DialogWindow
        if (window) {
            session.setExtra("convert", true)
            window.accept()
            session.setExtra("convert", false)
        }
    }

    spacing: Ez.Metrics.sectionSpacing
    Layout.fillWidth: true
    // the sections at the top without a list, the buttons right under them
    Layout.fillHeight: root.given === 4 || root.count > 0
    Layout.alignment: Qt.AlignTop

    Ez.CallCommandLink {
        id: link
        session: root.session
    }

    /** A field of the schema, shown for its mode */
    component ModeField: SchemaField {
        required property string fieldId
        required property bool chosen
        session: root.session
        field: root.session.schema.field(fieldId)
        bound: chosen
        visible: chosen
    }
    /** A button greyed for a reason: its tooltip */
    component ReasonButton: Ez.Button {
        id: reasonButton
        required property string reason
        required property string about
        enabled: reason === ""
        Ez.OriginTip {
            toolTip: reasonButton.reason !== "" ? reasonButton.reason : reasonButton.about
        }
    }

    Ez.Section {
        title: qsTr("Command")

        Ez.Form {
            Ez.FormLabel {
                text: qsTr("Command code")
            }
            RowLayout {
                spacing: Ez.Metrics.columnSpacing
                ModeField {
                    fieldId: "codeMode"
                    chosen: true
                    Layout.fillWidth: false
                    Layout.preferredWidth: 150
                }
                ModeField {
                    fieldId: "code"
                    chosen: root.codeMode === 0
                }
                ModeField {
                    fieldId: "codeVariable"
                    chosen: root.codeMode !== 0
                }
                // the same code by its name
                Ez.RefComboBox {
                    objectName: "codeName"
                    visible: root.codeMode === 0
                    choices: link.commands.some(one => one.value === root.code)
                             ? link.commands : [{ value: root.code, text: link.codeText(root.code) }].concat(link.commands)
                    jsonData: root.session
                    key: visible ? "/parameters/1" : ""
                    Layout.fillWidth: true
                    Layout.preferredWidth: 220
                }
            }
            Ez.FormLabel {
                text: qsTr("Text")
            }
            RowLayout {
                spacing: Ez.Metrics.columnSpacing
                ModeField {
                    fieldId: "textMode"
                    chosen: true
                    Layout.fillWidth: false
                    Layout.preferredWidth: 150
                }
                ModeField {
                    fieldId: "textText"
                    chosen: root.textMode === 0
                }
                ModeField {
                    fieldId: "textString"
                    chosen: root.textMode === 1
                }
                ModeField {
                    fieldId: "textVariable"
                    chosen: root.textMode === 2
                }
            }
        }
        RowLayout {
            spacing: Ez.Metrics.columnSpacing
            ReasonButton {
                objectName: "loadCopied"
                text: qsTr("Load Copied Command")
                reason: link.loadReason
                about: qsTr("Fills the code, the text and the parameters with those of the command copied in a list of commands")
                onClicked: link.loadCopied()
            }
            ReasonButton {
                objectName: "convertToCommand"
                text: qsTr("Convert to Command")
                reason: link.convertReason
                about: qsTr("Closes the window and writes the command called in place of this Call Command: %1").arg(link.codeText(root.code))
                onClicked: root.convert()
            }
            Item {
                Layout.fillWidth: true
            }
        }
    }

    Ez.Section {
        title: qsTr("Parameters")
        Layout.fillHeight: root.given === 4 || root.count > 0

        SchemaForm {
            session: root.session
            only: [1]
            Layout.fillHeight: false
        }

        // values written in the command
        Controls.ScrollView {
            id: scroll
            objectName: "values"
            /** A value was added: shown once its row is there */
            property bool toEnd: false
            visible: root.given === 3 && root.count > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: valueRows.implicitWidth + 20
            Layout.minimumHeight: Math.min(valueRows.implicitHeight, 160)
            // many of them scroll, the window made higher shows more
            implicitHeight: Math.min(valueRows.implicitHeight, 360)
            contentWidth: availableWidth

            Ez.Form {
                id: valueRows
                width: scroll.availableWidth
                columns: 3
                onImplicitHeightChanged: {
                    if (scroll.toEnd) {
                        scroll.toEnd = false
                        Qt.callLater(() => { scroll.contentItem.contentY = Math.max(0, implicitHeight - scroll.height) })
                    }
                }

                Repeater {
                    model: root.count
                    delegate: Ez.FormLabel {
                        required property int index
                        text: qsTr("Parameter %1").arg(index)
                        Layout.row: index
                        Layout.column: 0
                    }
                }
                // what it is in the command called
                Repeater {
                    model: root.count
                    delegate: Ez.FormLabel {
                        id: nameLabel
                        required property int index
                        readonly property var entry: root.names[index] ?? null
                        objectName: "value" + index + "Name"
                        text: entry ? entry.name : ""
                        visible: root.names.some(one => one.name !== "")
                        elide: Text.ElideRight
                        Layout.row: index
                        Layout.column: 1
                        Layout.preferredWidth: 170
                        Layout.maximumWidth: 170

                        HoverHandler {
                            id: nameHover
                        }
                        // all of it, with its section: the fields packed in the parameter, one per line
                        Controls.ToolTip.visible: nameHover.hovered && Controls.ToolTip.text !== ""
                        Controls.ToolTip.text: entry && (truncated || entry.details !== entry.name) ? entry.details : ""
                        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    }
                }
                Repeater {
                    model: root.count
                    delegate: RowLayout {
                        id: entry
                        required property int index
                        readonly property string name: "value" + index
                        // the mode in a nibble of the parameters after the values
                        readonly property string modeKey: "/parameters/%1@%2:4".arg(root.modesAt + Math.floor(index / 4)).arg(4 * (index % 4))
                        readonly property string valueKey: "/parameters/" + (5 + index)
                        readonly property int mode: root.revision < 0 ? 0 : Number(root.session.value(modeKey) ?? 0)

                        spacing: Ez.Metrics.columnSpacing
                        Layout.row: index
                        Layout.column: 2
                        Layout.fillWidth: true

                        Ez.ComboBox {
                            objectName: entry.name + "Mode"
                            model: root.modes
                            jsonData: root.session
                            key: entry.modeKey
                            Layout.preferredWidth: 130
                            // a variable from the first one, not V[0]
                            onActivated: if (currentValue !== 0 && root.parameter(5 + entry.index) < 1) root.session.set(entry.valueKey, 1)
                        }
                        Ez.SpinBox {
                            objectName: entry.name
                            visible: entry.mode === 0
                            from: -2147483648
                            to: 2147483647
                            jsonData: root.session
                            key: visible ? entry.valueKey : ""
                        }
                        // what the number chooses there: an item of a list, an entry of the database
                        Ez.Label {
                            objectName: entry.name + "Meaning"
                            visible: entry.mode === 0
                            text: root.names[entry.index]?.meaning ?? ""
                            color: Ez.Metrics.mutedTextColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.preferredWidth: 100
                        }
                        // the box of a value in a variable only: a command has many values
                        Loader {
                            active: entry.mode !== 0
                            visible: active
                            Layout.fillWidth: true
                            Layout.preferredWidth: 200
                            sourceComponent: Ez.RefComboBox {
                                objectName: entry.name + "Variable"
                                openRange: root.session.maniac
                                database: root.session.database
                                listKey: "variables"
                                jsonData: root.session
                                key: entry.valueKey
                            }
                        }
                        Ez.Button {
                            objectName: entry.name + "Remove"
                            text: qsTr("Remove")
                            onClicked: root.removeValue(entry.index)
                        }
                    }
                }
            }
        }

        RowLayout {
            visible: root.given === 3
            spacing: Ez.Metrics.columnSpacing
            Ez.Button {
                objectName: "addValue"
                text: qsTr("Add Parameter")
                onClicked: root.addValue()
            }
            Item {
                Layout.fillWidth: true
            }
        }

        // expressions, one per line
        Ez.Note {
            visible: root.given === 4
            text: root.session.extra("expressionsReadable") === false
                  ? qsTr("The expressions could not be read: they are kept as they are unless new ones are typed.")
                  : qsTr("One expression per line, a parameter each: V[1] + 1, rand(1, 6)...")
            Layout.fillWidth: true
        }
        Controls.ScrollView {
            visible: root.given === 4
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 420
            Layout.minimumHeight: 100

            Ez.TextArea {
                objectName: "expressions"
                font: Ez.Metrics.monospaceFont
                wrapMode: TextEdit.NoWrap
                Component.onCompleted: text = String(root.session.extra("expressions") ?? "")
                onTextChanged: {
                    if (activeFocus) {
                        root.session.setExtra("expressions", text)
                    }
                }
            }
        }
    }
}
