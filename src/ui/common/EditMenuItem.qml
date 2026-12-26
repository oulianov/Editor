// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/**
 * Cut, Copy, Paste or Delete in an Ez.ContextMenu: its text and icon, the
 * same in every menu. What it does (onTriggered) and when (enabled) are
 * the menu's.
 */
Controls.MenuItem {
    id: root

    /** "cut", "copy", "paste" or "delete" */
    required property string kind
    readonly property Ez.ContextMenu contextMenu: menu as Ez.ContextMenu

    text: {
        switch (kind) {
        case "cut":
            return qsTranslate("EditActions", "Cut")
        case "copy":
            return qsTranslate("EditActions", "Copy")
        case "paste":
            return qsTranslate("EditActions", "Paste")
        case "delete":
            return qsTranslate("EditActions", "Delete")
        }
        return ""
    }
    icon.source: contextMenu ? contextMenu.iconFolder + "edit-" + kind : ""
}
