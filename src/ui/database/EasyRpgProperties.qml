// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ActorWidget"

import QtQuick
import org.easyrpg.editor as Ez

/**
 * The EasyRPG Properties of an entry of the database (a hero, a monster, a
 * skill...) on its page: what only EasyRPG Player reads, in every game (its
 * tag says so), edited in a window (Edit..., pushEditCustom).
 *
 *   EasyRpgProperties { dialog: "EnemyEasyRpgDialog"; page: root }
 */
Ez.Section {
    id: root

    /** The window: an EasyRpgOptionsDialog */
    property string dialog
    /** The page of the entry */
    property DatabaseEntryPage page: null

    objectName: "groupEasyRpgProperties"
    title: qsTr("EasyRPG Properties")
    origin: "player"

    Ez.Button {
        id: edit
        objectName: "pushEditCustom"
        text: qsTr("Edit...")
        onClicked: Ez.Editor.exec(root.dialog, { entry: root.page.entry, database: root.page.database,
                                                 rpg2k3: root.page.rpg2k3 }, edit)
    }
}
