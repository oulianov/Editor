// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ChangeActorGraphicWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * Change Hero Graphic: the hero (p0), the character (the string of the
 * command, its index in p1) and its transparency. Another hero chosen shows
 * the character of the database.
 */
ColumnLayout {
    id: root

    required property Ez.CommandEditSession session
    readonly property string title: qsTranslate("EventCommandPalette", "Change Hero Graphic")
    readonly property int hero: session.revision < 0 ? 0 : session.read("hero")
    property bool opened: false
    /** Maniac Patch: the hero from a variable (its mode in p3) */
    readonly property bool heroFromVariable: session.revision < 0 ? false : session.read("heroMode") !== 0
    /** Maniac Patch: the file from a string or the index from a variable (modes in p3) */
    readonly property bool modal: session.revision < 0 ? false : session.read("fileNameMode") !== 0 || session.read("fileIndexMode") !== 0

    /** Shows the character of the hero chosen */
    function applyDefault() {
        if (hero > 0 && !heroFromVariable && !modal) {
            root.session.set("/string", root.session.database.str("actors/%1/character_name".arg(hero - 1)))
            root.session.set("/parameters/1", root.session.database.num("actors/%1/character_index".arg(hero - 1)))
        }
    }

    // the character of the hero chosen; a new command too (RPG Maker's)
    onHeroChanged: if (opened) applyDefault()
    Component.onCompleted: {
        if (session.isNew && (session.value("/string") ?? "") === "") {
            applyDefault()
        }
        opened = true
    }

    spacing: Ez.Metrics.sectionSpacing
    Layout.fillWidth: true
    // the sections at the top, the buttons right under them
    Layout.fillHeight: false
    Layout.alignment: Qt.AlignTop

    Ez.Section {
        title: qsTr("Actor")
        CommandField {
            session: root.session
            fieldId: "hero"
            name: "comboActor_arg0"
            Layout.fillWidth: true
            Layout.preferredWidth: 240
        }
    }
    Ez.Section {
        title: qsTr("Character Graphic")
        Ez.SpriteField {
            objectName: "viewChar"
            // not the graphic of a string or of a variable
            enabled: !root.modal
            preview: "CharSet"
            jsonData: root.session
            key: "/string"
            indexKey: "/parameters/1"
            transparent: root.session.revision < 0 ? false : root.session.read("translucent") !== 0
        }
        CommandField {
            session: root.session
            fieldId: "translucent"
            name: "checkTrans_arg2"
        }
    }
    Ez.Section {
        // Maniac Patch: the file from a string, the index from a variable
        title: qsTranslate("ManiacCommandWidget", "Maniac Patch")
        visible: root.session.maniac || root.modal
        SchemaRows {
            session: root.session
            ids: ["fileName", "fileIndex"]
            names: ({ fileName: "charManiacFile", fileIndex: "charManiacIndex" })
        }
    }
}
