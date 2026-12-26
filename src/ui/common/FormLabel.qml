// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import org.easyrpg.editor as Ez

/** The label of a row of an Ez.Form */
Ez.Label {
    id: root

    /** The add-on it comes from (Ez.Origins: "maniac"...): its tag after its
     *  text, what the game needs over it while it does not run it. The page
     *  greys it (enabled) */
    property string origin: ""
    /** What is set is not run by the game: the tag says so (Ez.OriginTag.warning) */
    property bool originWarning: false
    /** false: no tag of its own (its section has it), the tooltip alone */
    property bool originTagged: true
    /** The objectName of the tag (named after the field: the control has its name) */
    property string originTagName: ""

    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter

    rightPadding: mark.room
    Ez.OriginMark {
        id: mark
        origin: root.origin
        warning: root.originWarning
        tagged: root.originTagged
        tagName: root.originTagName
        textEnd: active ? root.leftPadding + root.contentWidth : 0
    }
}
