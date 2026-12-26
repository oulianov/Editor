// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "MoveRouteDialog"

import QtQuick
import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/**
 * A move route, like RPG Maker's "Move Route" window: the custom movement
 * of an event page. The moves are a MoveRouteModel, which the C++ that
 * opened the window reads on OK (CommandEditing).
 */
Ez.DialogWindow {
    id: root

    required property Ez.MoveRouteModel moves

    objectName: "MoveRouteDialog"
    stateKey: "MoveRouteDialog"
    title: qsTr("Move Route")
    standardButtons: Controls.DialogButtonBox.Ok | Controls.DialogButtonBox.Cancel | Controls.DialogButtonBox.Help
    helpTopic: "move-route"

    MoveRouteList {
        moves: root.moves
        // the switch list, as RPG Maker's (its names can be changed there)
        pickSwitch: (id, code, from) => Ez.Pickers.pickEntry({ list: "switches", id: id, title: root.moves.commandName(code) }, from)
    }
}
