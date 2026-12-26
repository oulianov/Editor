// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * A push button as high as the fields beside it. Its text is centred: an
 * icon named but missing from the icon themes takes no room beside it
 * (Breeze keeps the room of any icon name it is given). An accent button
 * stands out: the one action its place suggests (the toolbar's Update).
 */
Controls.Button {
    id: root

    /** Drawn in the accent color of the theme (the colors of a selection:
     *  the highlight, its text readable on it), light and dark */
    property bool accent: false
    /** The add-on it comes from (Ez.Origins: "maniac"...): its tag at the
     *  right, its text centred beside it. The tooltip is the button's to give */
    property string origin: ""
    /** What it is for is not run by the game: the tag says so (Ez.OriginTag.warning) */
    property bool originWarning: false

    // Breeze draws a button with the colors of the button set of the theme
    Kirigami.Theme.colorSet: accent ? Kirigami.Theme.Selection : Kirigami.Theme.Button
    Kirigami.Theme.inherit: false

    font: Ez.Metrics.font
    verticalPadding: Ez.Metrics.fieldPadding
    display: icon.name !== "" && icon.source.toString() === "" && !Ez.Editor.hasIcon(icon.name)
        ? Controls.AbstractButton.TextOnly : Controls.AbstractButton.TextBesideIcon

    // disabled: greyed (Ez.Metrics.disabledOpacity), on the face of an
    // enabled button (Breeze darkens it and drops its shadow: it looked pressed)
    opacity: enabled ? 1 : Ez.Metrics.disabledOpacity
    Binding {
        target: root.background
        property: "color"
        value: Ez.Metrics.palette.button
        when: !root.enabled && !root.flat && root.background !== null
    }
    // held down (or checked): Breeze's face of a pressed button in Plasma,
    // tinted with the highlight (Kirigami's theme off Plasma gives it a face
    // barely darker: the button did not seem to react); an accent button,
    // already in the highlight, darker
    Binding {
        target: root.background
        property: "color"
        value: root.accent ? Qt.darker(Kirigami.Theme.backgroundColor, 1.25)
            : Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, 0.4)
        when: root.enabled && !root.flat && (root.down || root.checked) && root.background !== null
    }

    // made only for a button of an add-on
    Loader {
        id: tag
        active: root.origin !== ""
        anchors.right: parent.right
        anchors.rightMargin: root.leftPadding
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: Ez.OriginTag {
            objectName: root.objectName + "Tag"
            origin: root.origin
            warning: root.originWarning
            toolTip: ""
        }
    }
    Binding {
        target: root
        property: "rightPadding"
        value: root.leftPadding + (tag.width > 0 ? tag.width + Ez.Metrics.columnSpacing : 0)
        when: tag.active
    }
}
