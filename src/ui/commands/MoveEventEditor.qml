// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "MoveRouteDialog"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/**
 * Move Event, like RPG Maker's window: who moves and how often, the moves
 * on the left (inserted before the line selected, the empty "<>" line at
 * the end), a button per kind of move on the right. The moves are the
 * session's MoveRouteModel (moveRoute): each change is the command's.
 *
 * Several moves are selected with Ctrl or Shift: Delete, Cut, Copy and
 * Paste (keys and menu) act on them; Enter or a double-click asks again
 * for the switch, graphic or sound of a move.
 */
ColumnLayout {
    id: root

    required property Ez.CommandEditSession session
    readonly property string title: qsTr("Move Event")
    readonly property var moves: session.moveRoute
    /** Maniac Patch: the target in a variable (1) or a variable pointer (2), bits 8-11 of p2 */
    readonly property int targetMode: session.revision < 0 ? 0 : Number(session.value("/parameters/2@8:4") ?? 0)
    /** Who can be moved: [{text, value}]; a target the map does not have is kept */
    readonly property var targets: {
        const list = [{ value: 10001, text: qsTr("Hero") }, { value: 10002, text: qsTr("Boat") },
                      { value: 10003, text: qsTr("Ship") }, { value: 10004, text: qsTr("Airship") },
                      { value: 10005, text: qsTr("This Event") }].concat(session.events)
        const current = moves.target
        if (!list.some(one => one.value === current)) {
            list.push({ value: current, text: String(current) })
        }
        return list
    }

    spacing: Ez.Metrics.sectionSpacing
    Layout.fillWidth: true
    Layout.fillHeight: true

    Ez.Form {
        Ez.FormLabel {
            text: qsTr("Target")
        }
        RowLayout {
            spacing: Ez.Metrics.columnSpacing
            Layout.fillWidth: true
            // the mode of the Maniac Patch, in its games or while the command has
            // one (then a warning tag in the other games)
            Ez.ComboBox {
                objectName: "moveTargetMode"
                visible: root.session.maniac || root.targetMode !== 0
                enabled: Ez.Origins.available("maniac")
                model: [{ value: 0, text: qsTranslate("ManiacCommandWidget", "Constant") },
                        { value: 1, text: qsTranslate("ManiacCommandWidget", "Variable") },
                        { value: 2, text: qsTranslate("ManiacCommandWidget", "Variable pointer") }]
                currentIndex: Math.max(0, indexOfValue(root.targetMode))
                onActivated: {
                    if (currentValue === root.targetMode) {
                        return
                    }
                    // another kind of target: the first event, the first variable
                    if ((currentValue !== 0) !== (root.targetMode !== 0)) {
                        root.moves.target = currentValue === 0 ? 10005 : 1
                    }
                    root.session.set("/parameters/2@8:4", currentValue)
                }
                Ez.OriginTip {
                    origin: "maniac"
                }
            }
            Ez.OriginTag {
                objectName: "moveTargetModeTag"
                origin: "maniac"
                warning: true
                visible: root.targetMode !== 0 && !Ez.Origins.available(origin)
            }
            Ez.RefComboBox {
                objectName: "moveTarget"
                visible: root.targetMode === 0
                choices: root.targets
                Layout.fillWidth: true
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(root.moves.target))
                onVisibleChanged: if (visible) currentIndex = Math.max(0, indexOfValue(root.moves.target))
                onActivated: root.moves.target = currentValue
            }
            Ez.RefComboBox {
                objectName: "moveTargetVariable"
                visible: root.targetMode !== 0
                database: root.session.database
                listKey: "variables"
                Layout.fillWidth: true
                currentIndex: Math.max(0, root.moves.target - 1)
                onActivated: (index) => root.moves.target = index + 1
            }
        }
        Ez.FormLabel {
            text: qsTr("Frequency")
        }
        Ez.ComboBox {
            objectName: "moveFrequency"
            model: [1, 2, 3, 4, 5, 6, 7, 8]
            textRole: ""
            valueRole: ""
            Layout.fillWidth: true
            Component.onCompleted: currentIndex = Math.max(0, Math.min(7, root.moves.frequency - 1))
            onActivated: root.moves.frequency = currentIndex + 1
        }
    }

    MoveRouteList {
        moves: root.moves
        // the switch list, as RPG Maker's (its names can be changed there)
        pickSwitch: (id, code, from) => root.session.pickEntry("switches", id, false, from)
    }
}
