// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * Cut, Copy, Paste, Delete or Clear in an Ez.ContextMenu: its text and icon,
 * the same in every menu. What it does (onTriggered) and when (enabled) are
 * the menu's. A destructive one is red (its text and its icon), greyed as
 * the others while disabled.
 */
Controls.MenuItem {
    id: root

    /** "cut", "copy", "paste", "delete" or "clear" */
    required property string kind
    property bool destructive: false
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
        case "clear":
            return qsTranslate("EditActions", "Clear")
        }
        return ""
    }
    // the icon of Delete is red in every menu
    icon.source: contextMenu ? contextMenu.iconFolder + "edit-" + kind + (destructive && kind === "clear" ? "-red" : "") : ""

    Binding {
        target: root.contentItem
        property: "color"
        value: Kirigami.Theme.negativeTextColor
        when: root.destructive && root.enabled
    }
}
