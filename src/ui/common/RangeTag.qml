// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * The badge of a number out of its range (Ez.SpinBox's and Ez.RefComboBox's
 * openRange), as the tags of the add-ons (Ez.OriginTag): an exclamation mark
 * in the color of the warnings. Its tooltip says the range.
 */
Rectangle {
    id: root

    /** The range the number is out of */
    property int from: 0
    property int to: 0
    property string toolTip: qsTr("Out of the usual range, %1 to %2").arg(from).arg(to)
    /** What it shows, for the scripts (expect NAMERange !) */
    readonly property string text: letter.text

    implicitWidth: Math.max(implicitHeight, letter.implicitWidth + 6)
    implicitHeight: letter.implicitHeight + 1
    radius: 3
    color: Kirigami.Theme.negativeTextColor

    Text {
        id: letter
        anchors.centerIn: parent
        text: "!"
        font.family: Ez.Metrics.font.family
        font.pointSize: Ez.Metrics.font.pointSize * 0.85
        font.bold: true
        color: Ez.Origins.dark ? "#1b1b1b" : "#ffffff"
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.ArrowCursor
    }

    Controls.ToolTip.visible: hover.hovered && root.toolTip !== ""
    Controls.ToolTip.text: root.toolTip
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
}
