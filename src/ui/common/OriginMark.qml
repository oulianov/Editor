// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.easyrpg.editor as Ez

/**
 * The mark of an add-on on a control (the origin of Ez.CheckBox,
 * Ez.RadioButton and Ez.FormLabel): its tag after the text (Ez.OriginTag),
 * and over the control what the game needs while it does not run it
 * (Ez.OriginTip). Put inside the control, it fills it; made only for a
 * control of an add-on. The control leaves room for the tag at its right.
 */
Loader {
    id: root

    /** Where the text of the control ends: the tag after it */
    property real textEnd: 0
    property string origin
    /** What is set is not run by the game (Ez.OriginTag.warning) */
    property bool warning: false
    /** false: the tooltip only (the section of the control has the tag) */
    property bool tagged: true
    /** The objectName of the tag */
    property string tagName
    /** The room the tag takes after the text, 0 without a tag */
    readonly property real room: (item as Mark)?.room ?? 0

    anchors.fill: parent
    active: origin !== "" && (tagged || !Ez.Origins.available(origin))
    sourceComponent: Mark {}

    component Mark: Item {
        readonly property real room: tag.width > 0 ? tag.width + Ez.Metrics.columnSpacing : 0
        Ez.OriginTag {
            id: tag
            objectName: root.tagName
            origin: root.tagged ? root.origin : ""
            warning: root.warning
            x: root.textEnd + Ez.Metrics.columnSpacing
            anchors.verticalCenter: parent.verticalCenter
        }
        Ez.OriginTip {
            origin: root.origin
        }
    }
}
