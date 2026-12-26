// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/** An option. With jsonData and key it shows a bool (or a number: not 0) of the project's data. The tag of its
 *  add-on (origin) is named after it: its objectName and "Tag" */
Controls.CheckBox {
    id: root

    property var jsonData: null
    property string key: ""
    /** The add-on it comes from (Ez.Origins: "maniac"...): its tag after its
     *  text, what the game needs over it while it does not run it. The page
     *  greys it (enabled) */
    property string origin: ""
    /** What is set is not run by the game: the tag says so (Ez.OriginTag.warning) */
    property bool originWarning: checked && !Ez.Origins.available(origin)
    /** false: no tag of its own (its section has it), the tooltip alone */
    property bool originTagged: true

    font: Ez.Metrics.font
    verticalPadding: Ez.Metrics.optionPadding

    // disabled: greyed (Ez.Metrics.disabledOpacity), its box as an enabled
    // one's (Breeze darkens it: it looked filled)
    opacity: enabled ? 1 : Ez.Metrics.disabledOpacity
    Binding {
        target: root.indicator
        property: "color"
        value: Ez.Metrics.palette.button
        when: !root.enabled && root.indicator !== null
    }
    // the room of its box counted while it is hidden too (Breeze counts it
    // only while the box shows: the window of a page of tabs not shown
    // opened narrower than that page)
    Binding {
        target: root.contentItem
        property: "leftPadding"
        value: (root.contentItem?.horizontalPadding ?? 0) + (root.indicator?.width ?? 0) + (root.contentItem?.spacing ?? 0)
        when: !root.visible && !root.mirrored && root.contentItem !== null && root.indicator !== null && root.indicator.width > 0
    }

    Ez.OriginMark {
        id: mark
        origin: root.origin
        warning: root.originWarning
        tagged: root.originTagged
        tagName: root.objectName + "Tag"
        textEnd: active ? root.leftPadding + root.contentItem.implicitWidth : 0
    }
    Binding {
        target: root
        property: "rightPadding"
        value: root.horizontalPadding + mark.room
        when: mark.room > 0
    }

    Ez.JsonField {
        id: field
        source: root.jsonData
        path: root.key
    }
    Binding {
        target: root
        property: "checked"
        value: !!field.value
        when: field.valid
        restoreMode: Binding.RestoreNone
    }
    onToggled: {
        if (field.valid) {
            field.value = checked
        }
    }
}
