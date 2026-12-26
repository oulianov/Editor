// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/** The percentage of each resistance rank, A to E (a_rate... of the entry): the picture of the rank and a spin box (name + "A"...) */
ColumnLayout {
    id: root

    /** The attribute or condition (a JsonView) */
    property var entry: null
    /** The objectNames of the spin boxes, before their letter */
    property string name
    property int to: 100
    /** The lowest rate of rank E (the others: 0) */
    property int lowestE: 0
    property string suffix

    spacing: Ez.Metrics.rowSpacing

    Repeater {
        model: 5
        RowLayout {
            id: rate
            required property int index
            spacing: Ez.Metrics.columnSpacing
            Image {
                source: "qrc:/ranks/rank" + rate.index
                sourceSize.width: 16
                sourceSize.height: 16
            }
            Ez.SpinBox {
                objectName: root.name + "ABCDE"[rate.index]
                jsonData: root.entry
                key: "abcde"[rate.index] + "_rate"
                from: rate.index === 4 ? root.lowestE : 0
                to: root.to
                suffix: root.suffix
                Layout.fillWidth: true
            }
        }
    }
}
