// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/**
 * The tabs of a window (Ez.TabButton), in the font of the forms. More tabs
 * than fit in its width: two arrows at its right scroll them; the current
 * one is kept in view.
 */
Controls.TabBar {
    id: root

    readonly property ListView tabs: contentItem as ListView
    /** The tabs need more than its width */
    readonly property bool scrolls: width > 0 && contentWidth > width

    /** Scrolls to the tabs hidden at the left (-1) or at the right (1) */
    function scroll(side: int) {
        const middle = tabs.height / 2
        if (side < 0) {
            tabs.positionViewAtIndex(tabs.indexAt(tabs.contentX + 1, middle), ListView.End)
        } else {
            tabs.positionViewAtIndex(tabs.indexAt(tabs.contentX + tabs.width - 1, middle), ListView.Beginning)
        }
    }

    /** The current tab in view, whole */
    function showCurrent() {
        if (scrolls && currentIndex >= 0) {
            tabs.positionViewAtIndex(currentIndex, ListView.Contain)
        }
    }
    // once the tabs are placed
    onCurrentIndexChanged: Qt.callLater(showCurrent)
    onScrollsChanged: Qt.callLater(showCurrent)

    font: Ez.Metrics.font
    rightPadding: scrolls ? arrows.width : 0
    // the tabs stop before the arrows
    Component.onCompleted: tabs.clip = Qt.binding(() => root.scrolls)

    /** An arrow: as high as the tabs, narrow */
    component Arrow: Controls.ToolButton {
        implicitWidth: 20
        implicitHeight: root.availableHeight
        padding: 2
        focusPolicy: Qt.NoFocus
        autoRepeat: true
        opacity: enabled ? 1 : Ez.Metrics.disabledOpacity
        icon.width: 16
        icon.height: 16
    }
    // a property: an item declared in the bar would be a tab
    readonly property Item arrows: Row {
        parent: root
        visible: root.scrolls
        x: root.width - width
        y: root.topPadding

        Arrow {
            objectName: "tabsLeft"
            icon.name: "arrow-left"
            enabled: root.tabs && !root.tabs.atXBeginning
            onClicked: root.scroll(-1)
        }
        Arrow {
            objectName: "tabsRight"
            icon.name: "arrow-right"
            enabled: root.tabs && !root.tabs.atXEnd
            onClicked: root.scroll(1)
        }
    }
}
