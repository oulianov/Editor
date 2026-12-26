// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "AttributeWidget"

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * An attribute of the database: its name, whether weapons or magic deal
 * it, and the damage it does to each resistance rank (A to E; RPG Maker
 * 2003 allows a negative E rate, which heals).
 */
DatabaseEntryPage {
    id: root

    Ez.Form {
        Ez.FormLabel {
            text: qsTr("Name:")
        }
        Ez.TextField {
            objectName: "lineName"
            jsonData: root.entry
            key: "name"
            limit: 8
            Layout.fillWidth: true
        }
    }

    Ez.Section {
        objectName: "groupBox_55"
        title: qsTr("Attribute Type")
        Ez.RadioGroup {
            jsonData: root.entry
            key: "type"
            choices: [
                { name: "radioWeapon", text: qsTr("Weapon") },
                { name: "radioMagic", text: qsTr("Magic") },
            ]
        }
    }

    Ez.Section {
        objectName: "groupBox_56"
        title: qsTr("Damage Multiplier")
        RankRates {
            entry: root.entry
            name: "spin"
            to: 100000
            lowestE: root.rpg2k3 ? -99999 : 0
            suffix: qsTr(" %")
            Layout.fillWidth: false
        }
    }
}
